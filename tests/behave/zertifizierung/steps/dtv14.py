"""Schritte zu den Anforderungen des DTV von 2014 (docs/anforderungen-dtv-2014.md)."""
import json
import re
import time

from behave import given, step, then, when

import modell
from hilfen import drucke, geraet, netzgeraet, text, turnier, zeile_mit, zeilen
from steps.wdsf import gib_frei, gruppen, lade, runde, sende_vom_netz, werte_fuer

ZWEI_TAENZE = ["Langsamer Walzer", "Tango"]  # am Gerät genügen zwei Tänze


def lade_dtv(context, paare, **mehr):
    return lade(context, paare, **{"wdsf": False, "richter": 5, **mehr})


# --- 1 Turnierverwaltung ----------------------------------------------------------

@then("hat das Turnier genau einen Sieger")
def s(context):
    z = context.programm.tu("ergebnis", turnier=context.T)["zeilen"]
    assert len([x for x in z if x["von"] == 1 and x["bis"] == 1]) == 1, z


@given("eine DTV-Vorrunde mit {n:d} Paaren steht zur Auslosung")
def s(context, n):
    lade_dtv(context, n).beginne()


@then("sind in jedem Tanz {g:d} gleich große Gruppen, und jedes Paar tanzt einmal")
def s(context, g):
    los, alle = gruppen(context), sorted(runde(context)["startnummern"])
    assert len(los) == len(modell.DTV_TAENZE), los
    for tanz in los:
        assert len(tanz) == g and len({len(x) for x in tanz}) == 1 and sorted(sum(tanz, [])) == alle, tanz


@then("die Gruppen sind von Tanz zu Tanz verschieden")
def s(context):
    assert len({json.dumps(x) for x in gruppen(context)}) == len(modell.DTV_TAENZE), gruppen(context)


@then("die Gruppen sind in allen Tänzen gleich und wirklich gelost")
def s(context):
    los = gruppen(context)
    assert all(x == los[0] for x in los) and sorted(los[0]) != [sorted(runde(context)["startnummern"])[i:i + 8] for i in (0, 8, 16)], los


@given("eine Formationsrunde mit {n:d} Teams steht zur Auslosung")
def s(context, n):
    context.execute_steps("Angenommen ein Formationsturnier nach TSO 2027, Turnierform LT, mit %d Teams\n"
                          "Wenn ich die erste Runde im Regelfall anlege" % n)


@when("ich die Startfolge auslose")
def s(context):
    context.programm.tu("lose", turnier=0, gruppen=1, startwert=4)


@when("ich die Startfolge {ordnung} festlege")
def s(context, ordnung):
    context.programm.tu("antworten", vorgabe=True)
    assert context.programm.tu("startfolge", turnier=0, ordnung=ordnung.capitalize())["ok"], context.programm.fragen


@when("ich die von Hand geloste Startfolge {folge} eingebe")
def s(context, folge):
    context.programm.tu("antworten", vorgabe=True)
    assert context.programm.tu("startfolge", turnier=0, folge=[int(x) for x in re.findall(r"\d+", folge)])["ok"], context.programm.fragen


def startfolge(context):
    return [nr for g in runde(context)["auslosung"]["gruppen"][0] for nr in g]


@then("ist die Startfolge {folge}")
def s(context, folge):
    assert startfolge(context) == [int(x) for x in re.findall(r"\d+", folge)], startfolge(context)


@then("steht jedes der {n:d} Teams einmal in der Startfolge, nicht nach Nummern geordnet")
def s(context, n):
    f = startfolge(context)
    assert sorted(f) == list(range(11, 11 + n)) and f not in (sorted(f), sorted(f, reverse=True)), f


@when("Team {nr:d} in der Vorrunde disqualifiziert wird")
def s(context, nr):
    context.programm.tu("lose", turnier=0, gruppen=1, startwert=4)
    context.fahrt.weiter()
    context.programm.tu("ausfall", turnier=0, nummer=nr, abTanz=0, art="Disqualifikation")
    r = context.fahrt.runde()
    vorn = [n for n in sorted(r["startnummern"]) if n != nr][:r["zuQualifizieren"]]
    context.fahrt.trage_ein(lambda t, x: x.update(
        wertungen=[[[1 if n in vorn else 0] * len(t["wertungsrichter"]) for n in x["startnummern"]]], zettelstandBekannt=True,
        erfassteZettel=list(t["wertungsrichter"])))
    context.fahrt.weiter()


@when("ich nach der gewerteten Vorrunde Startnummer {nr:d} als nicht angetreten austrage")
def s(context, nr):
    context.fahrt.werte_kreuze(6)
    context.programm.tu("antworten", vorgabe=True)
    assert context.programm.tu("nichtAngetreten", turnier=0, nummern=[nr])["ok"], context.programm.fragen
    context.fahrt.naechste_runde(6)
    context.fahrt.bis_ergebnis()


@then("steht Startnummer {nr:d} nicht im Ergebnis, die übrigen {n:d} Paare haben einen Platz")
def s(context, nr, n):
    z = context.programm.tu("ergebnis", turnier=0)["zeilen"]
    assert len(z) == n and nr not in [x["startnummer"] for x in z] and max(x["bis"] for x in z) == n, z


@given("ein Turnier der Form {form} mit {n:d} Paaren, die Startnummern {a:d} bis {b:d} sind gesetzt")
def s(context, form, n, a, b):
    lade_dtv(context, n, richter=9, turnierform=form, startklasse="S", taenze=["Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"])
    for m in context.v["turniere"][0]["meldungen"]:
        if a <= m["startnummer"] <= b:
            m["gesetztFuerRunde"] = 2
    context.programm.lade(context.v)
    context.gesetzt = list(range(a, b + 1))
    context.fahrt.beginne()


@then("tanzen die gesetzten Paare die Vorrunde nicht mit, aber die nächste Runde")
def s(context):
    alle, erste = {m["startnummer"] for m in turnier(context)["meldungen"]}, runde(context)
    assert set(erste["startnummern"]) == alle - set(context.gesetzt), erste["startnummern"]
    context.fahrt.zur_wertung()
    context.fahrt.werte_kreuze(erste["zuQualifizieren"])
    context.fahrt.naechste_runde(erste["zuQualifizieren"])
    assert set(context.gesetzt) <= set(runde(context)["startnummern"]), runde(context)["startnummern"]


@then("hat das Programm die Zahl der Kreuze nach der Turnierform vorgeschlagen")
def s(context):
    context.vorschlag = context.fahrt.runde()["zuQualifizieren"]
    assert 0 < context.vorschlag < len(context.fahrt.runde()["startnummern"]), context.vorschlag


@then("steht auf jedem Wertungsrichterzettel „{vorgabe}“")
def s(context, vorgabe):
    zettel = drucke(context, "Wertungsrichterzettel", 0)["zettel"]
    assert len(zettel) == 5 and all(z["vorgabe"] == vorgabe for z in zettel), [z["vorgabe"] for z in zettel]


@given("ein Turnier mit {n:d} Paaren, Startnummer {a:d} fehlt entschuldigt und Startnummer {b:d} unentschuldigt")
def s(context, n, a, b):
    lade_dtv(context, n)
    context.programm.tu("antworten", vorgabe=True)
    context.fahrt.weiter()
    context.programm.tu("alleAnwesend", turnier=0)
    context.programm.tu("anwesenheit", turnier=0, nummer=a, wert="entschuldigt")
    context.programm.tu("anwesenheit", turnier=0, nummer=b, wert="unentschuldigt")


@then("steht Startnummer {nr:d} unter „Nicht startend“ als {wie}")
def s(context, nr, wie):
    teil = next(a for a in context.blatt["abschnitte"] if "Nicht startend" in a["ueberschrift"])
    z = next(z for z in teil["zeilen"] if str(nr) in z)
    assert any(re.search(r"\b%s\b" % wie, x) for x in z), z


# --- 2 und 3 Auswertung und Ausdrucke ------------------------------------------------

@then("nennt das Deckblatt Turnierleiter, Beisitzer und alle {n:d} Wertungsrichter")
def s(context, n):
    namen = [w["name"] for w in context.programm.stand()["wertungsrichter"]]
    inhalt = [" ".join(z) for z in zeilen(context.blatt)]
    assert len(namen) == n and all(any(x in z for z in inhalt) for x in namen), inhalt
    for rolle, name in (("Turnierleiter", "Theo Leitung"), ("Beisitzer", "Britta Beisitz")):
        assert any(z.startswith(rolle) and name in z for z in inhalt), inhalt


@then("nennt das Deckblatt die Chairperson")
def s(context):
    assert any(z[0] == "Chairperson:" and "Carl Vorsitz" in z for z in zeilen(context.blatt)), zeilen(context.blatt)


@then("stehen dort die Startnummern {a:d} bis {b:d} mit Namen")
def s(context, a, b):
    for nr in range(a, b + 1):
        assert "Muster%d" % (nr - 10) in " ".join(zeile_mit(context.blatt, nr)), zeile_mit(context.blatt, nr)


@then("hat jeder Zettel die Startnummern {a:d} bis {b:d}, ein leeres Feld je Tanz und eine Zeile für die Summe")
def s(context, a, b):
    zettel = context.blatt["zettel"]
    assert len(zettel) == 5
    for z in zettel:
        assert [int(n) for n in z["nummern"]] == list(range(a, b + 1)) and len(z["taenze"]) == len(modell.DTV_TAENZE), z
        assert z["summenzeile"] and not z["eintraege"] and not z["summen"], z


@then("steht dort je Tanz jede Gruppe mit ihren Startnummern")
def s(context):
    los = gruppen(context)
    a = context.blatt["abschnitte"]
    assert len(a) == len(los), text(context.blatt)
    for tanz, x in zip(los, a):
        assert [sorted(int(n) for n in re.findall(r"\d+", z[1])) for z in x["zeilen"]] == tanz, (x["zeilen"], tanz)


@then("steht dort die Startfolge {folge}")
def s(context, folge):
    ist = [int(z[1]) if z[0] != "" and len(z) > 1 and z[1].isdigit() else int(z[0]) for z in zeilen(context.blatt)]
    assert ist == [int(x) for x in re.findall(r"\d+", folge)], zeilen(context.blatt)


@then("lassen sich „{listen}“ drucken, jede mit den {n:d} Startnummern der Endrunde")
def s(context, listen, n):
    for name in listen.split("“, „"):
        blatt = drucke(context, name, len(turnier(context)["runden"]) - 1 if "Endrunde" in name or "Skating" in name else -1)
        inhalt = text(blatt)
        assert all(re.search(r"\b%d\b" % nr, inhalt) for nr in range(11, 11 + n)), (name, inhalt[:1500])


@then("lässt sich „{liste}“ drucken")
def s(context, liste):
    assert zeilen(drucke(context, liste)), text(context.blatt)[:500]


# --- 4 Digitale Wertung --------------------------------------------------------------

def auf_die_geraete(context, n, **mehr):
    lade_dtv(context, n, taenze=ZWEI_TAENZE, **mehr).beginne().zur_wertung()
    gib_frei(context)


@given("eine DTV-Vorrunde mit {n:d} Paaren auf den Geräten")
def s(context, n):
    auf_die_geraete(context, n)


@given("eine DTV-Vorrunde mit {n:d} Paaren auf den Geräten, Startnummer {nr:d} ist noch nicht da")
def s(context, n, nr):
    lade_dtv(context, n, taenze=ZWEI_TAENZE)
    context.execute_steps("Angenommen Startnummer %d fehlt unentschuldigt\nUnd die Vorrunde wird ausgelost" % nr)
    context.fahrt.weiter()
    gib_frei(context)


@when("das Gerät von Wertungsrichter A {n:d} % Akku meldet")
def s(context, n):
    g = netzgeraet(context, "A")
    assert g.hole("GET", "auftrag?akku=%d&laedt=0" % n)[0] == 200


@when("das Gerät von Wertungsrichter A {n:d} % Akku meldet und lädt")
def s(context, n):
    assert netzgeraet(context, "A").hole("GET", "auftrag?akku=%d&laedt=1" % n)[0] == 200


@then("warnt der Turnierrechner nicht vor leeren Akkus")
def s(context):
    a = context.programm.tu("akku", turnier=0)
    assert a["warnung"] == "" and "Akku" not in a["kurz"], a


@then("warnt der Turnierrechner vor dem leeren Akku von Wertungsrichter A")
def s(context):
    a = context.programm.tu("akku", turnier=0)
    assert "A " in a["warnung"] and "15 %" in a["warnung"] and "1 Akku fast leer" in a["kurz"], a


@given("Wertungsrichter A ist im Browser angemeldet")
def s(context):
    context.netz = netzgeraet(context, "A")
    assert context.netz.hole("GET", "auftrag")[0] == 200


@when("der Turnierrechner das Werten im Browser abschaltet")
def s(context):
    context.freigabe = context.netz.runde()["freigabe"]
    context.vorher = runde(context)["wertungen"]
    context.programm.tu("browserwertung", an=False)
    context.add_cleanup(lambda: context.programm.tu("browserwertung", an=True))


@then("nimmt der Turnierrechner aus dem Browser weder Anmeldung noch Wertung an")
def s(context):
    g = context.netz
    for methode, pfad in (("GET", "start"), ("GET", "auftrag"), ("POST", "anmelden"), ("PUT", "runde/%s/entwurf" % context.freigabe),
                          ("POST", "runde/%s/absenden" % context.freigabe)):
        antwort = g.hole(methode, pfad, None if methode == "GET" else {"pin": "0000", "geraet": "x", "revision": 99})
        assert antwort[0] == 403, (pfad, antwort)
    assert runde(context)["wertungen"] == context.vorher


@when("der Auswerter am Turnierrechner ein Kreuz von Wertungsrichter A ändert")
def s(context):
    tippe_kreuz(context, [])


def tippe_kreuz(context, begruendung):
    context.vorher = runde(context)["wertungen"]
    context.programm.tu("antworten", vorgabe=True, kennwoerter=begruendung)
    context.programm.tu("tippe", turnier=0, runde=0, tanz=0, zeile=0, wr=0)
    context.gefragt = list(context.programm.fragen)


@then("das Programm verlangt eine neue Unterschrift des Wertungsrichters")
def s(context):
    assert any("neuen Unterschrift" in f and "Korrektur …" in f for f in context.gefragt), context.gefragt


@when("der Auswerter mit der Begründung „{grund}“ ein Kreuz von Wertungsrichter A ändert")
def s(context, grund):
    tippe_kreuz(context, [grund])


@then("der Turnierbericht vermerkt den neuen Papierzettel mit der Begründung „{grund}“")
def s(context, grund):
    bericht = text(drucke(context, "Turnierbericht"))
    assert "neu unterschriebenen Papierzettel" in bericht and grund in bericht, bericht[:3000]


@then("zeigt der Turnierrechner bei Wertungsrichter A {n:d} % und bei den anderen keinen Stand")
def s(context, n):
    richter = context.programm.tu("digiStand", turnier=0, runde=0)["status"]["freigaben"][0]["wertungsrichter"]
    assert [w["akku"] for w in richter] == [n] + [None] * 4, richter


@when("Wertungsrichter A die Startnummern {liste} einzeln antippt")
def s(context, liste):
    g = geraet(context, "A")
    g.beginne()
    assert g.angekreuzt() == [], g.angekreuzt()
    context.beschriftungen = g.seite.locator("button:visible:not(.kachel)").all_inner_texts()
    context.schritte = []
    for nr in re.findall(r"\d+", liste):
        g.kreuze_an(int(nr))
        context.schritte.append(g.angekreuzt())


@then("kam mit jedem Tipp genau ein Kreuz dazu")
def s(context):
    assert [len(x) for x in context.schritte] == list(range(1, len(context.schritte) + 1)), context.schritte


@then("kein Knopf setzt mehrere Kreuze auf einmal")
def s(context):
    assert context.beschriftungen and not [b for b in context.beschriftungen if re.search(r"\b(alle|all|sämtliche)\b", b, re.I)], context.beschriftungen
    g = geraet(context, "A")
    tasten = g.seite.locator("#wurzel button:visible:not(.kachel):not([disabled])")
    for i in range(tasten.count()):  # was sonst noch in der Ansicht steht: keine Taste kreuzt mehr als ein Paar an
        if tasten.nth(i).locator("xpath=ancestor::*[@id='fuss']").count():
            continue
        vorher = g.angekreuzt()
        tasten.nth(i).tap()
        assert len(set(g.angekreuzt()) - set(vorher)) <= 1, (tasten.nth(i).inner_text(), g.angekreuzt())


@then("zeigt das Gerät deutsche Texte")
def s(context):
    g = geraet(context, "A")
    g.beginne()
    assert "Tanz bestätigen" in g.text() and "Langsamer Walzer" in g.text(), g.text()


@then("zeigt das Gerät englische Texte")
def s(context):
    inhalt = geraet(context, "A").text()
    assert "Confirm dance" in inhalt and "Tanz bestätigen" not in inhalt, inhalt


@then("nennt das Gerät {gesetzt:d} gesetzte von {soll:d} verlangten Kreuzen")
def s(context, gesetzt, soll):
    felder = [x.replace("\n", " ") for x in geraet(context, "A").seite.locator(".zaehlleiste > div").all_inner_texts()]
    assert felder[0].startswith("%d " % soll) and any(re.match(r"%d gesetzt" % gesetzt, x, re.I) for x in felder), felder


@when("Startnummer {nr:d} doch noch kommt und der Auswerter das Paar in die Runde aufnimmt")
def s(context, nr):
    context.programm.tu("antworten", vorgabe=True)
    context.programm.tu("anwesenheit", turnier=0, nummer=nr, wert="anwesend")
    assert context.programm.tu("nachtrag", turnier=0)["ok"], context.programm.fragen


@then("steht Startnummer {nr:d} auf den Geräten aller Wertungsrichter")
def s(context, nr):
    for kennung in "ABCDE":
        g = netzgeraet(context, kennung, "netz-" + kennung)
        for _ in range(20):  # der geänderte Stand geht gebündelt an die Geräte, das dauert bis zu einer Sekunde
            context.programm.tu("ablauf", turnier=0)
            nummern = g.runde()["startnummern"]
            if nr in nummern:
                break
            time.sleep(0.25)
        assert nr in nummern, (kennung, nummern)


@given("Wertungsrichter A hat unterschrieben und abgesendet")
def s(context):
    sende_vom_netz(context, "A")


@when("sein Gerät danach andere Kreuze schickt")
def s(context):
    r = context.netz.runde()
    werte = [list(reversed(x)) for x in werte_fuer(r)]
    context.vorher = runde(context)["wertungen"]
    context.antwort = context.netz.hole("POST", "runde/%s/absenden" % r["freigabe"], {
        "revision": 9, "werte": werte, "fest": [x["stand"] for x in r["taenze"]], "unterschrift": [[1, 1, 90, 90, 200, 10]]})


@then("bleibt die Wertung am Turnierrechner unverändert")
def s(context):
    assert runde(context)["wertungen"] == context.vorher


@then("ist seine Unterschrift gelöscht und das Gerät verlangt eine neue")
def s(context):
    b = context.programm.tu("digiBoegen", turnier=0, runde=0, wr=1)
    assert not b["abgesendet"] and b["unterschrift"] == 0, b
    assert context.netz.runde()["unterschrift"] is True


@when("er berichtigt, neu unterschreibt und absendet")
def s(context):
    context.vorher = runde(context)["wertungen"]
    g, r = context.netz, context.netz.runde()
    werte = [[1 if i > 1 else 0 for i in range(len(r["startnummern"]))] for _ in r["taenze"]]
    antwort = g.hole("POST", "runde/%s/absenden" % r["freigabe"], {
        "revision": 20, "werte": werte, "fest": [x["stand"] for x in r["taenze"]], "unterschrift": [[5, 5, 400, 200, 600, 50]]})
    assert antwort[0] == 200, antwort
    context.programm.tu("ablauf", turnier=0)


@then("gelten die neuen Kreuze mit der neuen Unterschrift")
def s(context):
    assert context.programm.tu("digiBoegen", turnier=0, runde=0, wr=1)["unterschrift"] == 1
    assert [z[0] for z in runde(context)["wertungen"][0]] == [0, 0] + [1] * 6, runde(context)["wertungen"]


@then("sind auf dem ausgefüllten Zettel von Wertungsrichter A seine Kreuze und Summen")
def s(context):
    z = next(z for z in drucke(context, "Ausgefüllte Wertungsrichterzettel", 0)["zettel"] if z["kuerzel"] == "A")
    assert z["eintraege"] == [["X"] * 6 + ["-"] * 2] * 2 and z["summen"] == ["2"] * 6 + ["0"] * 2, z


@when("{n:d} von 5 Wertungsrichtern bei Startnummer {nr:d} im {tanz} einen Lift werten")
def s(context, n, nr, tanz):
    for i, kennung in enumerate("ABCDE"):
        lifts = [[nr] if name == tanz and i < n else [] for name in ZWEI_TAENZE]
        # Das „L“ steht statt eines Kreuzes: ein anderes Paar bekommt es, damit die Zahl stimmt.
        def werte(w):
            if i < n:
                w[ZWEI_TAENZE.index(tanz)][nr - 11], w[ZWEI_TAENZE.index(tanz)][-1] = 0, 1
        sende_vom_netz(context, kennung, werte, lifts=lifts, bestaetigt=True)
        assert context.antwort[0] == 200, context.antwort
    context.befunde = context.programm.tu("digiStand", turnier=0, runde=0)["befunde"]


@then("weist der Turnierrechner auf {n:d} von 5 und auf die Pflicht zur Disqualifikation von Startnummer {nr:d} hin")
def s(context, n, nr):
    assert any("Nr. %d: %d von 5" % (nr, n) in b and "Disqualifikation Pflicht" in b for b in context.befunde), context.befunde


@then("nennt der Turnierrechner {n:d} von 5 bei Startnummer {nr:d}, aber keine Pflicht zur Disqualifikation")
def s(context, n, nr):
    b = [b for b in context.befunde if "Nr. %d:" % nr in b and "Lift" in b]
    assert b and "%d von 5" % n in b[0] and "Pflicht" not in b[0], context.befunde

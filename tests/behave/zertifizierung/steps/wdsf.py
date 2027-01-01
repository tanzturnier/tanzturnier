"""Schritte zu den Zertifizierungsanforderungen der WDSF."""
import fcntl
import glob
import hashlib
import json
import os
import re
import shutil

from behave import given, then, when

import modell
import wdsfdaten
from hilfen import WDSF_TOKEN, drucke, geraet, netzgeraet, text, turnier, wdsf, zeilen
from unterbau import Geraet

WURZEL = os.path.join(os.path.dirname(os.path.abspath(__file__)), *[".."] * 4)
TESTDATEN = os.path.join(WURZEL, "tests", "daten")
ZEHN_TAENZE = ["Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"] + modell.WDSF_TAENZE
ZWEI_TAENZE = ["Samba", "Rumba"]  # am Gerät genügen zwei Tänze
VORRUNDE = 0


def nummern(liste):
    """„11, 12 und 13“ → [11, 12, 13]"""
    return [int(x) for x in re.findall(r"\d+", liste)]


def lade(context, paare, **mehr):
    context.v = modell.veranstaltung(paare, **{"richter": 7, "wdsf": True, **mehr})
    context.programm.lade(context.v)
    context.fahrt = modell.Fahrt(context.programm)
    return context.fahrt


def runde(context, r=-1):
    return turnier(context)["runden"][r]


def ergebnis(context):
    return context.programm.tu("ergebnis", turnier=context.T)["zeilen"]


# --- Turniere -----------------------------------------------------------------

@given("ein WDSF-Turnier mit {n:d} Paaren")
def s(context, n):
    lade(context, n)


@given("ein DTV-Turnier mit {n:d} Paaren")
def s(context, n):
    lade(context, n, wdsf=False)


@given("ein gelaufenes WDSF-Turnier mit {n:d} Paaren")
def s(context, n):
    lade(context, n).ganz()


@given("eine WDSF-Vorrunde mit {n:d} Paaren steht zur Auslosung")
def s(context, n):
    lade(context, n).beginne()


@given("die Vorrunde wird ausgelost")
@when("die Vorrunde ausgelost wird")
def s(context):
    p = context.programm
    p.tu("antworten", vorgabe=True)
    context.fahrt.weiter()
    for m in turnier(context)["meldungen"]:
        if m["anwesenheit"] == "offen":
            p.tu("anwesenheit", turnier=0, nummer=m["startnummer"], wert="anwesend")
    context.fahrt.weiter()
    context.ablauf = p.tu("lose", turnier=0, gruppen=1, startwert=4)


@given("eine ausgeloste WDSF-Vorrunde mit {n:d} Paaren in {g:d} Gruppen")
def s(context, n, g):
    lade(context, n).beginne()
    context.programm.tu("lose", turnier=0, gruppen=g, startwert=4)


@given("eine ausgeloste WDSF-Vorrunde mit {n:d} Paaren in {g:d} Gruppen, Startnummer {nr:d} fehlt")
def s(context, n, g, nr):
    lade(context, n)
    context.v["turniere"][0]["meldungen"][nr - 11]["anwesenheit"] = "fehltUnentschuldigt"
    context.programm.lade(context.v)
    fehlt(context, nr, "unentschuldigt")
    context.execute_steps("Angenommen die Vorrunde wird ausgelost")
    context.programm.tu("lose", turnier=0, gruppen=g, startwert=4)


@given("Startnummer {nr:d} fehlt {art}")
def fehlt(context, nr, art):
    context.programm.tu("anwesenheit", turnier=0, nummer=nr, wert=art)


@given("die Endrunde ist erreicht")
def s(context):
    f = context.fahrt
    f.zur_wertung()
    f.werte_kreuze(6)
    f.naechste_runde(6)


# --- 1 Sicherheit --------------------------------------------------------------

@given("ein WDSF-Turnier mit {n:d} Paaren, dessen Chairperson das Kennwort „{wort}“ gesetzt hat")
def s(context, n, wort):
    lade(context, n)
    assert context.programm.tu("kennwort", tun="setzen", wert=wort)["ok"]


@given("die Vorrunde ist gewertet, aber nicht abgeschlossen")
def s(context):
    context.fahrt.beginne().zur_wertung()
    context.fahrt.werte_kreuze(6)


@given("die Vorrunde ist gewertet und abgeschlossen")
def s(context):
    context.fahrt.beginne().zur_wertung()
    context.fahrt.werte_kreuze(6)
    context.fahrt.naechste_runde(6)


@given("Wertungsrichter A hat seinen Bogen der Vorrunde digital abgegeben")
def s(context):
    context.fahrt.beginne().zur_wertung()
    gib_frei(context)
    sende_vom_netz(context, "A")


def aendere_kreuz(context, kennwoerter):
    """Leertaste auf dem Kreuz von Wertungsrichter A für das erste Paar im ersten Tanz."""
    context.vorher = runde(context, VORRUNDE)["wertungen"]
    beendet = bool(runde(context, VORRUNDE).get("beendet"))
    if beendet:  # ohne „Korrigieren …“ nimmt die beendete Runde keine Taste an
        context.programm.tu("tippe", turnier=0, runde=VORRUNDE, tanz=0, zeile=0, wr=0)
        assert runde(context, VORRUNDE)["wertungen"] == context.vorher
    context.programm.tu("antworten", antworten=[True] if beendet else [], vorgabe=False, kennwoerter=kennwoerter)
    context.programm.tu("tippe", turnier=0, runde=VORRUNDE, tanz=0, zeile=0, wr=0, korrigieren=beendet)
    context.gefragt = [f for f in context.programm.fragen if f.startswith("Kennwort")]


@when("der Auswerter ohne Kennwort ein Kreuz der Vorrunde ändert")
def s(context):
    aendere_kreuz(context, [])


@when("der Auswerter mit dem Kennwort „{wort}“ ein Kreuz der Vorrunde ändert")
def s(context, wort):
    aendere_kreuz(context, [wort])


@then("ist die Wertung unverändert")
def s(context):
    assert context.gefragt, "Das Programm hat nicht nach dem Kennwort gefragt"
    assert runde(context, VORRUNDE)["wertungen"] == context.vorher


@then("ist die Wertung geändert")
def s(context):
    jetzt = runde(context, VORRUNDE)["wertungen"]
    assert jetzt[0][0][0] == 1 - context.vorher[0][0][0], (jetzt[0][0], context.vorher[0][0])
    jetzt[0][0][0] = context.vorher[0][0][0]
    assert jetzt == context.vorher, "Mehr als dieses eine Kreuz hat sich geändert"


@then("nach einem Kennwort wurde nicht gefragt")
def s(context):
    assert not context.gefragt, context.gefragt


@then("der Turnierbericht vermerkt die Freigabe der Chairperson")
def s(context):
    vermerke = context.programm.tu("ablauf", turnier=0)["vermerke"]
    assert any("Chairperson" in str(v) for v in vermerke), vermerke
    bericht = text(drucke(context, "Turnierbericht"))
    assert "Kennwort" in bericht or "freigegeben" in bericht, bericht


@then("gilt das Kennwort „{wort}“ weiter")
def s(context, wort):
    assert context.programm.tu("kennwort", wert=wort)["ok"]


@then("das Kennwort „{wort}“ gilt nicht")
def s(context, wort):
    assert not context.programm.tu("kennwort", wert=wort)["ok"]


@then("die gespeicherte Datei enthält „{wort}“ nicht")
def s(context, wort):
    pfad = context.programm.tu("sicherungen") and sorted(glob.glob(os.path.join(context.ordner, "veranstaltung-*.json")), key=os.path.getmtime)[-1]
    inhalt = json.load(open(pfad, encoding="utf-8"))
    assert inhalt["chairKennwort"]["salz"] and inhalt["chairKennwort"]["wert"]
    assert wort not in json.dumps(inhalt, ensure_ascii=False)


@then("erinnert das Programm vor dem Start an das Kennwort der Chairperson")
def s(context):
    context.programm.tu("antworten", vorgabe=True)
    fragen = str(context.programm.tu("ablauf", turnier=0))
    context.fahrt.weiter()
    fragen += str(context.programm.fragen)
    context.programm.tu("alleAnwesend", turnier=0)
    a = context.fahrt.weiter()
    fragen += str(context.programm.fragen) + str(a)
    assert "Chairperson hat noch kein Kennwort" in fragen, fragen


@given("die Veranstaltung ist gespeichert")
def s(context):
    context.pfad = os.path.join(context.ordner, "turniertag-%d.json" % len(os.listdir(context.ordner)))
    context.programm.tu("speichern", pfad=context.pfad)
    context.programm.tu("oeffnen", pfad=context.pfad)


@when("das Turnier bis zur Endrunde läuft und auf ein zweites Laufwerk gesichert wird")
def s(context):
    context.fahrt.beginne().zur_wertung()
    context.fahrt.werte_kreuze(6)
    context.programm.tu("speichern", pfad=context.pfad)
    context.programm.tu("oeffnen", pfad=context.pfad)
    context.fahrt.naechste_runde(6)
    context.zweites = os.path.join(context.ordner, "zweites-laufwerk")
    os.makedirs(context.zweites, exist_ok=True)
    context.programm.tu("sichern", zweitesZiel=context.zweites)
    context.gesichert = context.programm.stand()


@then("gibt es lesbare Sicherungen")
def s(context):
    context.sicherungen = context.programm.tu("sicherungen")["sicherungen"]
    assert context.sicherungen and all(x["lesbar"] for x in context.sicherungen), context.sicherungen


@then("auf dem zweiten Laufwerk liegt eine Sicherung")
def s(context):
    assert [f for _, _, dateien in os.walk(context.zweites) for f in dateien], "leer: " + context.zweites


@then("eine Sicherung lässt sich zurückholen")
def s(context):
    neueste = max(context.sicherungen, key=lambda x: os.path.getmtime(x["pfad"]))
    context.programm.lade(modell.veranstaltung(3, wdsf=True))  # der Stand ist verloren
    context.programm.tu("speichern", pfad=context.pfad)
    context.programm.tu("oeffnen", pfad=context.pfad)
    context.programm.tu("antworten", vorgabe=True)
    t = context.programm.tu("wiederherstellen", pfad=neueste["pfad"])["veranstaltung"]["turniere"][0]
    vorher = context.gesichert["turniere"][0]
    assert len(t["runden"]) == 2, (len(t["runden"]), neueste, context.sicherungen)
    for x, y in zip(t["runden"], vorher["runden"]):
        assert {k: (x.get(k), y.get(k)) for k in x.keys() | y.keys() if x.get(k) != y.get(k)} == {}


@then("kann ein anderes Programm die Veranstaltungsdatei lesen, kopieren und sperren")
def s(context):
    # Eine Dateisperre des Programms würde lockf mit einer Ausnahme beantworten; geprüft unter Linux.
    with open(context.pfad, "rb+") as f:
        fcntl.lockf(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        assert json.loads(f.read())["turniere"]
    shutil.copy(context.pfad, context.pfad + ".kopie")


@then("beschreibt „{datei}“ den Abschnitt „{abschnitt}“")
def s(context, datei, abschnitt):
    inhalt = open(os.path.join(WURZEL, "docs", datei), encoding="utf-8").read()
    teile = re.split(r"^## ", inhalt, flags=re.M)
    treffer = [t for t in teile if t.startswith(abschnitt)]
    assert treffer and len(treffer[0].split()) > 80, "Abschnitt fehlt oder ist leer: " + abschnitt


# --- 2 Auswertung --------------------------------------------------------------

def lehrbuch(teil):
    with open(os.path.join(TESTDATEN, "skating", "study-guide-2024.json"), encoding="utf-8") as f:
        return [x for x in json.load(f)[teil] if not x.get("ungueltig")]


def lade_endrunde(context, wertungen, taenze):
    """Eine Endrunde mit [Tanz][Paar][Wertungsrichter], wie sie der Auswerter eingibt."""
    paare, richter = len(wertungen[0]), len(wertungen[0][0])
    r = {"art": "endrunde", "startnummern": list(range(11, 11 + paare)), "wertungen": wertungen, "zettelstandBekannt": True,
         "erfassteZettel": list(range(1, richter + 1))}
    context.programm.lade(modell.veranstaltung(paare, richter=richter, wdsf=True, taenze=taenze, runden=[r]))


def mitte(platz):
    """„3“ → 3; ein geteilter Platz „2.5“ oder „2–3“ → 2,5 wie im Lehrbuch"""
    teile = [float(x) for x in platz.replace(",", ".").split("–")]
    return sum(teile) / len(teile)


@when("ich jeden Einzeltanz des Lehrbuchs als Endrunde eingebe")
def s(context):
    context.abweichend, context.geprueft = [], 0
    gruppen = {}
    for x in lehrbuch("einzeltaenze"):
        gruppen.setdefault((len(x["wertungen"]), len(x["wertungen"][0])), []).append(x)
    for liste in gruppen.values():
        for i in range(0, len(liste), 10):  # bis zu zehn Aufgaben als Tänze eines Turniers
            teil = liste[i:i + 10]
            lade_endrunde(context, [x["wertungen"] for x in teil], ZEHN_TAENZE[:len(teil)])
            blatt = drucke(context, "Wertungstabelle Endrunde", 0, sprache="en")
            assert len(blatt["abschnitte"]) >= len(teil), text(blatt)[:500]
            for x, a in zip(teil, blatt["abschnitte"]):
                spalte = a["spalten"].index("Place")
                ist = [mitte(z[spalte]) for z in a["zeilen"]]
                context.geprueft += 1
                if ist != x["plaetze"]:
                    context.abweichend.append("S. %d, %s: %s statt %s" % (x["seite"], x["name"], ist, x["plaetze"]))
    assert context.geprueft == len(lehrbuch("einzeltaenze")) > 80


@when("ich jede Endrunde des Lehrbuchs als Turnier eingebe")
def s(context):
    context.abweichend, context.geprueft = [], 0
    for x in lehrbuch("boegen"):
        lade_endrunde(context, x["wertungen"], ZEHN_TAENZE[:len(x["wertungen"])])
        je = {z["startnummer"]: (z["von"] + z["bis"]) / 2 for z in ergebnis(context)}
        ist = [je[nr] for nr in sorted(je)]
        context.geprueft += 1
        if ist != x["plaetze"]:
            context.abweichend.append("S. %d, %s: %s statt %s" % (x["seite"], x["name"], ist, x["plaetze"]))


@then("stimmen alle Plätze mit dem Lehrbuch überein")
def s(context):
    assert context.geprueft and not context.abweichend, "%d von %d weichen ab:\n%s" % (
        len(context.abweichend), context.geprueft, "\n".join(context.abweichend))


@given("eine WDSF-Weltmeisterschaft mit {n:d} Paaren, 4 davon in der Weltrangliste")
def s(context, n):
    lade(context, n, richter=10, turnierform="WDSF WM")
    wdsf(context).stelle(listen={"ranking": wdsfdaten.rangliste(context.v, {15: 1, 20: 2, 30: 7, 40: 60})})
    context.programm.tu("wdsfZugang", basis=wdsf(context).basis, token=WDSF_TOKEN)


@when("ich die Sternpaare aus der Weltrangliste übernehme")
def s(context):
    context.sterne = context.programm.tu("wdsfSternpaare", turnier=0)
    assert context.sterne["freilose"] == 3, context.sterne
    context.fahrt.beginne()


@when("Startnummer {nr:d} in der ersten Runde disqualifiziert wird")
def s(context, nr):
    context.fahrt.zur_wertung(gruppen=4)
    context.programm.tu("ausfall", turnier=0, nummer=nr, abTanz=0, art="Disqualifikation")


@then("tanzen die Sternpaare die erste Runde nicht mit")
@then("die Sternpaare tanzen die erste Runde nicht mit")
def s(context):
    dabei = runde(context, 0)["startnummern"]
    assert not {15, 20, 30} & set(dabei) and len(dabei) == 47, dabei


@then("sind die Startnummern {liste} gesetzt")
def s(context, liste):
    dabei = runde(context, 0)["startnummern"]
    assert not set(nummern(liste)) & set(dabei), dabei


@then("Startnummer {nr:d} auf Weltranglistenplatz {platz:d} ist nicht gesetzt")
def s(context, nr, platz):
    assert nr in runde(context, 0)["startnummern"]


@then("ist Startnummer {nr:d} disqualifiziert")
def s(context, nr):
    assert next(z for z in ergebnis(context) if z["startnummer"] == nr)["disqualifiziert"]


@then("teilen sich die Startnummern {a:d} bis {b:d} den Platz {platz:d}")
def s(context, a, b, platz):
    treffer = [z for z in ergebnis(context) if a <= z["startnummer"] <= b]
    assert len(treffer) == b - a + 1 and all(z["von"] == platz and z["bis"] == platz + b - a for z in treffer), treffer


@then("die Plätze {a:d} bis {b:d} sind je einmal vergeben")
def s(context, a, b):
    einzeln = sorted(z["von"] for z in ergebnis(context) if z["von"] == z["bis"])
    assert einzeln == list(range(a, b + 1)), einzeln


@then("bietet das Programm „{art}“ an")
def s(context, art):
    assert art in context.ablauf["eingabearten"], context.ablauf["eingabearten"]


@then("jeder Tanz hat für jeden Wertungsrichter und jedes Paar ein eigenes Feld")
def s(context):
    context.fahrt.weiter()
    t, r = turnier(context), runde(context)
    for d in range(len(t["taenze"])):
        for zeile, wr in ((0, 0), (len(r["startnummern"]) - 1, len(t["wertungsrichter"]) - 1)):
            context.programm.tu("tippe", turnier=0, runde=0, tanz=d, zeile=zeile, wr=wr)
    w = runde(context)["wertungen"]
    assert all(tanz[0][0] == 1 and tanz[-1][-1] == 1 and sum(map(sum, tanz)) == 2 for tanz in w), w


@then("bietet das Programm nur Eingaben einzelner Kreuze an")
def s(context):
    arten = context.ablauf["eingabearten"]
    assert arten and all(a.startswith("Einzelkreuze") for a in arten), arten


@then("bietet das Programm auch die Eingabe von Summen an")
def s(context):
    arten = context.ablauf["eingabearten"]
    assert [a for a in arten if not a.startswith("Einzelkreuze")], arten


# --- 3 Ausdrucke ----------------------------------------------------------------

@when("ich „{liste}“ auf Englisch drucke")
def s(context, liste):
    drucke(context, liste, sprache="en")


@when("ich „{liste}“ der {r:d}. Runde auf Englisch drucke")
def s(context, liste, r):
    drucke(context, liste, r - 1, sprache="en")


@when("ich den Wertungsrichterzettel der {r:d}. Runde nach Gruppen sortiert drucke")
def s(context, r):
    drucke(context, "Wertungsrichterzettel", r - 1, nachGruppen=True, sprache="en")


@then("stehen unter „{ueberschrift}“ die Startnummern {a:d} bis {b:d}")
def s(context, ueberschrift, a, b):
    abschnitt = next(x for x in context.blatt["abschnitte"] if x["ueberschrift"] == ueberschrift)
    assert [int(z[0]) for z in abschnitt["zeilen"]] == list(range(a, b + 1)), abschnitt["zeilen"]


@then("Startnummer {nr:d} steht mit beiden Namen da")
def s(context, nr):
    z = next(z for z in zeilen(context.blatt) if z[0] == str(nr))
    assert "Muster%d" % (nr - 10) in z[1] and "Beispiel%d" % (nr - 10) in z[1], z


@then("steht dort jeder Tanz mit seinen Gruppen, die Startnummern aufsteigend")
def s(context):
    los = runde(context)["auslosung"]["gruppen"]
    assert [a["ueberschrift"] for a in context.blatt["abschnitte"]] == ["Samba", "Cha Cha Cha", "Rumba", "Paso Doble", "Jive"]
    for tanz, a in zip(los, context.blatt["abschnitte"]):
        assert [nummern(z[1]) for z in a["zeilen"]] == [sorted(g) for g in tanz], (a["zeilen"], tanz)
        assert [z[0] for z in a["zeilen"]] == ["1", "2"]


@then("steht dort je Paar die ausgeloste Gruppe in jedem Tanz")
def s(context):
    los = runde(context)["auslosung"]["gruppen"]
    z = zeilen(context.blatt)
    assert [int(x[0]) for x in z] == list(range(11, 23)), z
    for x in z:
        soll = [str(next(i for i, g in enumerate(tanz) if int(x[0]) in g) + 1) for tanz in los]
        assert x[-5:] == soll and "Muster" in x[1], (x, soll)


@then("stehen dort die Kreuze jedes Wertungsrichters und die Summe je Paar")
def s(context):
    erster, letzter = zeilen(context.blatt)[0], next(z for z in zeilen(context.blatt) if z[0] == "18")
    assert erster[2:] == ["5"] * 7 + ["35"] and letzter[2:] == ["0"] * 8, (erster, letzter)


@then("steht dort jeder abgegebene Wert")
def s(context):
    inhalt = text(context.blatt)
    werte = {("%.2f" % (w / 100)) for e in runde(context)["ajs"]["wertungen"] for w in e[3:]}
    fehlt = [w for w in werte if w not in inhalt and w.replace(".", ",") not in inhalt]
    assert len(werte) > 10 and not fehlt, (fehlt, inhalt[:1500])


@then("stehen dort Startnummer {a:d} und {b:d} mit Namen und dem Platz „{platz}“")
def s(context, a, b, platz):
    z = zeilen(context.blatt)
    assert [(x[0], int(x[1])) for x in z] == [(platz, a), (platz, b)], z
    assert all("Muster%d" % (int(x[1]) - 10) in x[2] for x in z), z


@then("hat jeder Wertungsrichter einen leeren Zettel mit den Startnummern {a:d} bis {b:d} in dieser Reihenfolge")
def s(context, a, b):
    zettel = context.blatt["zettel"]
    assert [z["kuerzel"] for z in zettel] == list("ABCDEFG"), [z["kuerzel"] for z in zettel]
    for z in zettel:
        assert [int(n) for n in z["nummern"]] == list(range(a, b + 1)) and not z["eintraege"], z


@then("stehen die Startnummern je Tanz nach Gruppe und darin aufsteigend")
def s(context):
    los = runde(context)["auslosung"]["gruppen"]
    gedruckt = {}
    for z in context.blatt["zettel"]:
        if z["kuerzel"] == "A":
            for tanz in z["taenze"]:
                gedruckt[tanz] = [int(n) for n in z["nummern"]]
    assert len(gedruckt) == 5, gedruckt
    for tanz, name in zip(los, ("Samba", "Cha Cha Cha", "Rumba", "Paso Doble", "Jive")):
        assert gedruckt[name] == [n for g in tanz for n in sorted(g)], (name, gedruckt[name], tanz)


DEUTSCH = re.compile(r"\b(Startnummer\w*|Paare?|Runde|Vorrunde|Endrunde|Zwischenrunde|Platz|Plätze|Wertungsrichter\w*|Verein|Tanz|Tänze|Gruppen?|"
                     r"Kreuze?|Summe|Ergebnis\w*|Turnier\w*|Auslosung|und|oder|der|die|das|nicht|von|Latein|Beisitzer|Unterschrift)\b")
ERFUNDEN = re.compile(r"TSC Erfunden \d+|WDSF Open Musterstadt|Adult Latein|Musterstadt")  # Eingaben des Turniers, keine Ausgabe des Programms


@then("enthält der Ausdruck kein deutsches Wort und nur lateinische Schrift")
def s(context):
    b = {k: context.blatt[k] for k in ("titel", "angaben", "abschnitte", "zettel")}
    inhalt = ERFUNDEN.sub("", text(b).replace('"ueberschrift"', "").replace('"zeilen"', ""))
    werte = " ".join(re.findall(r'"((?:[^"\\]|\\.)*)"(?!:)', inhalt))
    assert len(werte) > 50, werte
    assert not DEUTSCH.search(werte), (DEUTSCH.findall(werte), werte[:800])
    assert all(ord(c) < 0x250 or 0x2000 <= ord(c) < 0x2300 for c in werte), [c for c in werte if ord(c) > 0x24f]


@then("stehen dort die Chairperson und jeder Wertungsrichter mit Buchstabe, Name und Land")
def s(context):
    z = zeilen(context.blatt)
    assert ["Chairperson", "Carl Vorsitz", "AUT"] == z[0][:3], z[0]
    richter = [x[:3] for x in z if x[0].startswith("Adjudicator")]
    assert richter == [["Adjudicator " + w["kennung"], w["name"], w["club"]["nation"]] for w in context.v["wertungsrichter"]], richter


@then("steht dort je Paar die Summe der Kreuze und ob es weiter ist")
def s(context):
    z = zeilen(context.blatt)
    assert [x[0] for x in z] == [str(n) for n in range(11, 19)], z
    assert all(x[3:] == ["35", "qualified"] for x in z[:6]) and all(x[3] == "0" and x[4].startswith("eliminated") for x in z[6:]), z


@then("steht dort je Tanz die Skatingtabelle mit den Plätzen jedes Wertungsrichters")
def s(context):
    a = context.blatt["abschnitte"]
    assert [x["ueberschrift"] for x in a[:5]] == ["Samba", "Cha Cha Cha", "Rumba", "Paso Doble", "Jive"]
    for x in a[:5]:
        assert x["spalten"][:8] == ["No."] + list("ABCDEFG") and "1–3" in x["spalten"] and "Place" in x["spalten"], x["spalten"]
        assert x["zeilen"][1][:8] == ["12"] + ["2"] * 7 and x["zeilen"][1][x["spalten"].index("Place")] == "2", x["zeilen"][1]


@then("steht Startnummer {nr:d} dort als „{wort}“")
@then("Startnummer {nr:d} als „{wort}“")
def s(context, nr, wort):
    treffer = [(a["ueberschrift"], z) for a in context.blatt["abschnitte"] for z in a["zeilen"] if str(nr) in z[:2]]
    assert treffer and all(wort in " ".join([k] + z) for k, z in treffer), treffer


@then("gibt es je Wertungsrichter {n:d} Ausfertigungen mit den Prüfsummen aller Runden")
def s(context, n):
    a = context.blatt["abschnitte"]
    for i, w in enumerate(context.v["wertungsrichter"]):
        eigene = [x for x in a if x["ueberschrift"].startswith("Adjudicator %s:" % w["kennung"])]
        assert len(eigene) == n, [x["ueberschrift"] for x in a]
        soll = [["First round", "1", "%04d" % pruefsumme(context, 0, i)], ["Final", "F", "%04d" % pruefsumme(context, 1, i)]]
        assert all(x["zeilen"] == soll for x in eigene), (eigene[0]["zeilen"], soll)


@then("jede hat Unterschriftszeilen für Wertungsrichter, Auswerter und Chairperson")
def s(context):
    for a in context.blatt["abschnitte"]:
        assert [u.split()[0] for u in a["unterschriften"]] == ["Adjudicator", "Scrutineer", "Chairperson"], a["unterschriften"]


ENGLISCH = {"Langsamer Walzer": "Waltz", "Cha-Cha-Cha": "Cha Cha Cha"}


def pruefsumme(context, r, wr):
    """Prüfsumme nach der Vorschrift der WDSF, unabhängig vom Programm gerechnet.

    Je Tanz ein Text aus den angekreuzten Startnummern (aufsteigend) oder in der Endrunde aus den Startnummern nach Platz;
    SHA-1 jedes Textes, nach dem Namen des Tanzes aneinander, davon SHA-1; die letzten beiden Bytes modulo 10000.
    """
    t = turnier(context)
    x = t["runden"][r]
    texte = {}
    for tanz, werte in zip(x.get("taenze") or t["taenze"], x["wertungen"]):
        paare = [(w[wr], nr) for nr, w in zip(x["startnummern"], werte) if w[wr] > 0]
        texte[ENGLISCH.get(tanz, tanz)] = "".join(str(nr) for _, nr in sorted(paare))
    h = hashlib.sha1(b"".join(hashlib.sha1(texte[n].encode()).digest() for n in sorted(texte))).digest()
    return (h[18] * 256 + h[19]) % 10000


# --- 4 Datenaustausch -------------------------------------------------------------

@when("ich das Token der WDSF eintrage und prüfe")
def s(context):
    context.meldung = context.programm.tu("wdsfZugang", basis=wdsf(context).basis, token=WDSF_TOKEN)["meldung"]


@when("ich ein falsches Token der WDSF eintrage und prüfe")
def s(context):
    context.meldung = context.programm.tu("wdsfZugang", basis=wdsf(context).basis, token="FALSCH")["meldung"]


@then("nimmt die WDSF das Token an")
def s(context):
    assert "nimmt das Token an" in context.meldung, context.meldung


@then("nimmt die WDSF das Token nicht an")
def s(context):
    assert context.meldung and "nimmt das Token an" not in context.meldung, context.meldung


def melde_bei_wdsf(context):
    w = wdsf(context)
    # Kein Wettbewerb in Deutschland: Dort ginge das Ergebnis zuerst an die ESV.
    w.stelle(teilnehmer=wdsfdaten.teilnehmer(context.v), offizielle=wdsfdaten.offizielle(context.v), wettbewerbsangaben={"country": "AUT"}, leeren=True)
    context.programm.tu("wdsfZugang", basis=w.basis, token=WDSF_TOKEN)
    w.stelle(leeren=True)


@given("ein gelaufenes Turnier, das bei der WDSF gemeldet ist")
def s(context):
    lade(context, 8).ganz()
    melde_bei_wdsf(context)


@given("ein gelaufenes Turnier, das bei der WDSF gemeldet ist, Startnummer {a:d} fehlte entschuldigt und Startnummer {b:d} unentschuldigt")
def s(context, a, b):
    lade(context, 9)
    fehlt(context, a, "entschuldigt")
    fehlt(context, b, "unentschuldigt")
    context.execute_steps("Angenommen die Vorrunde wird ausgelost")
    f = context.fahrt
    if f.runde()["art"] != "endrunde":
        f.weiter()
        f.werte_kreuze(6)
        f.naechste_runde(6)
    f.bis_ergebnis()
    melde_bei_wdsf(context)


@given("die WDSF kennt Startnummer {nr:d} nicht")
def s(context, nr):
    wdsf(context).stelle(teilnehmer=[t for t in wdsfdaten.teilnehmer(context.v) if t["number"] != nr])


@given("die WDSF führt nur den ersten Wertungsrichter")
def s(context):
    wdsf(context).stelle(offizielle=wdsfdaten.offizielle(context.v)[:1])


@when("ich die Offiziellen an die WDSF melde")
def s(context):
    context.programm.tu("antworten", vorgabe=True)
    context.offizielle = context.programm.tu("wdsfOffizielleHochladen", turnier=0)


@then("führt die WDSF Wertungsgericht und Chairperson mit Buchstabe und MIN, niemanden doppelt")
def s(context):
    dort = wdsf(context).stand()["offizielle"]
    v = context.v
    soll = {("Adjudicator", int(w["wdsfId"]), w["kennung"]) for w in v["wertungsrichter"]}
    chair = next(f for f in v["funktionaere"] if f["id"] == v["turniere"][0]["rollen"]["chairman"])
    soll.add(("Chairperson", int(chair["wdsfId"]), ""))
    ist = [(o["task"], int(o["min"]), o.get("letter", "")) for o in dort if o["task"] in ("Adjudicator", "Chairperson")]
    assert len(ist) == len(set(ist)) and set(ist) == soll, (ist, soll, context.offizielle)


@given("das Token darf bei der WDSF nur lesen")
def s(context):
    wdsf(context).stelle(nurLesen=True)


@when("ich das Ergebnis an die WDSF sende")
def s(context):
    context.programm.tu("antworten", vorgabe=True)
    context.upload = context.programm.tu("wdsfHochladen", turnier=0)
    context.beider = {t["number"]: t for t in wdsf(context).stand()["teilnehmer"]}


@then("hat die WDSF für alle {n:d} Paare Platz, Runden und jede Einzelwertung")
def s(context, n):
    assert context.upload["gesendet"] == n and not context.upload["meldungen"], context.upload
    plaetze = {z["startnummer"]: str(z["von"]) for z in ergebnis(context)}
    t = turnier(context)
    for nr, p in context.beider.items():
        assert p["rank"] == plaetze[nr], (nr, p["rank"], plaetze[nr])
        kuerzel = [r["name"] for r in p["rounds"]]
        assert kuerzel == (["1", "F"] if nr <= 16 else ["1"]), (nr, kuerzel)
        for r, eigene in zip(p["rounds"], t["runden"]):
            zeile = eigene["startnummern"].index(nr)
            for d, tanz in enumerate(r["dances"]):
                werte = eigene["wertungen"][d][zeile]
                endrunde = r["name"] == "F"
                je_wr = {s["adjudicator"]: s for s in tanz["scores"]}
                for i, wert in enumerate(werte):
                    if endrunde:
                        assert je_wr[9001 + i]["rank"] == wert, (nr, tanz)
                    else:
                        assert (9001 + i in je_wr) == (wert == 1), (nr, tanz, werte)


@then("steht „{eintrag}“ im Menü")
def s(context, eintrag):
    eintraege = context.programm.tu("menue")["eintraege"]
    assert eintrag in eintraege, eintraege


@then("hat die WDSF keine Änderung bekommen")
def s(context):
    u = context.upload
    assert u["gesendet"] == 0 and u["meldung"].startswith("Nicht gesendet"), u
    assert wdsf(context).stand()["anfragen"] == [], wdsf(context).stand()["anfragen"]


@then("ohne Bestätigung ließ sich nichts senden")
def s(context):
    assert context.upload["ohneBestaetigung"] is False


@then("sind {n:d} Paare gesendet, und das Programm nennt Startnummer {nr:d}")
def s(context, n, nr):
    assert context.upload["gesendet"] == n and not context.upload["abbruch"], context.upload
    assert any(str(nr) in m for m in context.upload["meldungen"]), context.upload["meldungen"]


@then("ist kein Paar gesendet, und das Programm nennt den Grund")
def s(context):
    u = context.upload
    assert u["gesendet"] == 0 and u["offen"] == 8 and (u["abbruch"] or u["meldungen"]), u
    assert all("rank" not in t for t in context.beider.values())


@when("ich das Ergebnis auf Englisch als HTML ausgebe")
def s(context):
    context.programm.tu("abschliessen", turnier=0)
    context.html = os.path.join(context.ordner, "html")
    context.dateien = context.programm.tu("html", ordner=context.html, sprache="en")["dateien"]


@then("nennen die Seiten alle {n:d} Paare mit Platz")
def s(context, n):
    seite = open(os.path.join(context.html, "turnier-7.html"), encoding="utf-8").read()
    zellen = [[re.sub("<[^>]+>", "", c).strip() for c in re.findall(r"<t[dh].*?</t[dh]>", z, re.S)] for z in re.findall(r"<tr.*?</tr>", seite, re.S)]
    for z in ergebnis(context):
        treffer = [x for x in zellen if str(z["startnummer"]) in x[1:3]]
        assert any(re.match(r"%d\b" % z["von"], x[0]) for x in treffer), (z, treffer)
    assert "index.html" in context.dateien and "<html lang=\"en\"" in seite, seite[:300]


@then("führt die WDSF Startnummer {nr:d} als „{status}“")
@then("die WDSF führt Startnummer {nr:d} als „{status}“")
def s(context, nr, status):
    assert context.beider[nr]["status"] == status and not context.beider[nr].get("rounds"), context.beider[nr]


# --- 5 Turnierablauf ----------------------------------------------------------------

@when("ich mit „{art}“ {g:d} Gruppen auslose")
def s(context, art, g):
    context.programm.tu("losart", turnier=0, wert=art)
    context.programm.tu("lose", turnier=0, gruppen=g, startwert=4)


@when("ich mit festen Gruppen nach Startnummern {g:d} Gruppen bilde")
def s(context, g):
    context.programm.tu("losart", turnier=0, wert="feste Gruppen nach Startnummer")
    context.programm.tu("lose", turnier=0, gruppen=g, startwert=4)


def gruppen(context):
    """[Tanz][Gruppe] mit sortierten Startnummern"""
    a = runde(context)["auslosung"]
    return [[sorted(g) for g in tanz] for tanz in a["gruppen"]]


@then("tanzt in jedem Tanz jedes Paar genau einmal")
def s(context):
    g = gruppen(context)
    assert len(g) == 5
    for tanz in g:
        assert [len(x) for x in tanz] == [8, 8, 8] and sorted(sum(tanz, [])) == list(range(11, 35)), tanz


@then("die Gruppen wechseln von Tanz zu Tanz")
def s(context):
    assert len({json.dumps(x) for x in gruppen(context)}) == 5, gruppen(context)


@then("die Gruppen sind in allen Tänzen gleich, aber nicht nach Startnummern geordnet")
def s(context):
    g = gruppen(context)
    assert all(x == g[0] for x in g) and g[0][0] != list(range(11, 19)), g


@then("stehen in der ersten Gruppe jedes Tanzes die Startnummern {a:d} bis {b:d}")
def s(context, a, b):
    assert all(x[0] == list(range(a, b + 1)) for x in gruppen(context)), gruppen(context)


@when("ich die Tänze auf „{folge}“ stelle")
def s(context, folge):
    context.programm.tu("tanzfolge", turnier=0, taenze=folge.split(", "))


@then("tanzt die Runde „{folge}“")
def s(context, folge):
    assert runde(context).get("taenze") == folge.split(", "), runde(context).get("taenze")


@then("die Vorrunde behält ihre Folge")
def s(context):
    t = turnier(context)
    assert (t["runden"][0].get("taenze") or t["taenze"]) == modell.WDSF_TAENZE


@when("ich mit jeder Turnierform für Einzelpaare ein Turnier bis zum Ergebnis führe")
def s(context):
    with open(os.path.join(WURZEL, "regelwerk", "wdsf-2027.json"), encoding="utf-8") as f:
        einzel = next(w for w in json.load(f)["wettbewerbsarten"] if w["name"] == "Einzel")
    context.sieger = {}
    for form in einzel["turnierformen"]:
        richter = form.get("wertungsrichterSoll") or (form.get("wertungsrichterZulaessig") or [form["wertungsrichterMin"]])[-1]
        try:
            lade(context, 13, richter=richter, turnierform=form["kuerzel"]).ganz()
            context.sieger[form["kuerzel"]] = [z["startnummer"] for z in ergebnis(context) if z["von"] == 1]
        except AssertionError as f:
            context.sieger[form["kuerzel"]] = str(f)[:300]


@then("hat jedes dieser Turniere einen Sieger")
def s(context):
    assert len(context.sieger) >= 5 and all(x == [11] for x in context.sieger.values()), context.sieger


@when("Startnummer {nr:d} in der Vorrunde disqualifiziert wird und das Turnier zu Ende läuft")
def s(context, nr):
    f, p = context.fahrt, context.programm
    f.zur_wertung()
    p.tu("ausfall", turnier=0, nummer=nr, abTanz=1, art="Disqualifikation")

    def ohne(t, r):
        modell.kreuze(t, r, 6)
        vorn = [n for n in sorted(r["startnummern"]) if n != nr][:6]
        r["wertungen"] = [[[1 if n in vorn else 0] * 7 for n in r["startnummern"]] for _ in t["taenze"]]
    f.trage_ein(ohne)
    f.naechste_runde(6)
    f.bis_ergebnis()


@then("Startnummer {nr:d} tanzt nicht in der Endrunde")
def s(context, nr):
    assert nr not in runde(context)["startnummern"] and len(runde(context)["startnummern"]) == 6


@when("ich {n:d} Kreuze verlange")
def s(context, n):
    context.fahrt.trage_ein(lambda t, r: r.update(zuQualifizieren=n))


@then("verlangt jeder Zettel „{text}“")
def s(context, text):
    assert len(context.blatt["zettel"]) == 7 and all(z["vorgabe"] == text for z in context.blatt["zettel"]), context.blatt["zettel"][0]


@when("ich das Programm auf Englisch stelle")
def s(context):
    context.texte = context.programm.tu("sprache", wert="en")["texte"]


@then("sind Menüs, Knöpfe und Felder englisch")
def s(context):
    erlaubt = {"Sprache / Language", "Deutsch"}
    deutsch = [t for t in context.texte if t not in erlaubt and DEUTSCH.search(ERFUNDEN.sub("", t))]
    assert len(context.texte) > 100 and not deutsch, deutsch
    assert {"File", "Quit", "Next"} & set(context.texte), context.texte[:40]


@then("tanzen die Startnummern {a:d} bis {b:d}")
def s(context, a, b):
    assert sorted(runde(context)["startnummern"]) == list(range(a, b + 1)), runde(context)["startnummern"]


@when("ich die Veranstaltung mit einem Turnier von der WDSF hole")
def s(context):
    wdsf(context).stelle(wettbewerbsangaben={"country": "AUT"})
    context.programm.tu("wdsfZugang", basis=wdsf(context).basis, token=WDSF_TOKEN)
    context.bericht = context.programm.tu("wdsfVeranstaltung", wettbewerb=0)


@then("haben die Wertungsrichter dieselben Buchstaben wie bei der WDSF")
def s(context):
    # Der Nachbau gibt der Person 10090001 den Buchstaben A, 10090002 das B und so fort.
    v = context.programm.stand()
    ist = {w["wdsfId"]: w["kennung"] for w in v["wertungsrichter"] if w["id"] in v["turniere"][0]["wertungsrichter"]}
    assert len(ist) >= 2 and all(b == chr(64 + int(m) - 10090000) for m, b in ist.items()), ist


# --- 6 Absolute Wertung ---------------------------------------------------------------

@given("ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 3.0")
def s(context):
    with open(os.path.join(TESTDATEN, "ajs", "testvektoren.json"), encoding="utf-8") as f:
        fall = context.fall = next(x for x in json.load(f)["vektoren"] if x["runde"] == "FINAL" and x["wertungsrichter"] == 12)
    lade(context, 6, richter=12, turnierform="WDSF WM").beginne()
    context.fahrt.zur_wertung()

    def werte(t, r):
        a = r["ajs"]
        assert r["verfahren"] == "ajs", r["verfahren"]
        # Vorgabe ist AJS 24; AJS 3.0 steht im Regelwerk daneben.
        a["regeln"] = next(x for x in wdsf_regelwerk()["regeln"]["ajsWeitere"] if x["fassung"] == "3.0")
        a.pop("kriterien", None)
        alle = [w for g in a["gruppen"] for w in g]
        a["gruppen"] = [alle[:6], alle[6:]]
        a["tanzarten"], a["toleranz"] = fall["tanzarten"], round(fall["toleranz"] * 100)
        gruppen = {"TQ+PS": iter(a["gruppen"][0]), "MM+CP": iter(a["gruppen"][1])}
        richter = {b: next(gruppen[k]) for b, k in fall["komponenten"].items()}
        a["wertungen"] = [[d, 11 + fall["startnummern"].index(int(nr)), richter[b], *[round(x * 100) for x in (w if isinstance(w, list) else [w])]]
                          for d, tanz in enumerate(fall["wertungen"]) for nr, je in tanz.items() for b, w in je.items()]
        modell._fertig(t, r)
    context.fahrt.trage_ein(werte)
    context.fahrt.weiter()


def wdsf_regelwerk():
    with open(os.path.join(WURZEL, "regelwerk", "wdsf-2027.json"), encoding="utf-8") as f:
        return json.load(f)


@given("ein gelaufenes Finale einer WDSF-Weltmeisterschaft nach AJS 24")
def s(context):
    """3 Paare, 3 Wertungsrichter, 1 Tanz mit zwei Werten; von Hand gerechnet.

    Plätze je Wertungsrichter und Wert: 11: 1 1 2 1 3 1, 12: 2 2 1 3 1 2, 13: 3 3 3 2 2 3.
    11 hat vier Einsen von sechs (Mehrheit) und gewinnt, 12 hat fünfmal Platz 2 oder besser, 13 bleibt.
    Nach Punkten läge 12 vorn (52,6 gegen 52,1 Punkte).
    """
    lade(context, 3, richter=3, turnierform="WDSF WM", taenze=["Samba"]).beginne()
    context.fahrt.zur_wertung()

    def werte(t, r):
        a = r["ajs"]
        assert a["regeln"]["fassung"] == "24", a["regeln"]["fassung"]
        a["tanzarten"], a["kriterien"] = ["gruppe"], 2
        je = {11: [[90, 90], [89, 90], [73, 89]], 12: [[89, 89], [90, 80], [90, 88]], 13: [[70, 70], [70, 81], [80, 70]]}
        a["wertungen"] = [[0, nr, wr + 1, w1 * 10, w2 * 10] for nr, richter in je.items() for wr, (w1, w2) in enumerate(richter)]
        modell._fertig(t, r)
    context.fahrt.trage_ein(werte)
    context.fahrt.weiter()


@then("entscheiden die Plätze der einzelnen Werte und nicht die Punktsumme")
def s(context):
    werte = runde(context)["ajs"]["wertungen"]
    summe = {nr: sum(sum(e[3:]) for e in werte if e[1] == nr) for nr in (11, 12, 13)}
    assert summe[12] > summe[11] > summe[13], summe
    assert {z["startnummer"]: z["von"] for z in ergebnis(context)} == {11: 1, 12: 2, 13: 3}, ergebnis(context)


@then("stimmen Punkte und Plätze mit der Rechentabelle überein")
def s(context):
    soll = context.fall["erwartet_regel"]
    assert [z["von"] for z in sorted(ergebnis(context), key=lambda z: z["startnummer"])] == soll["rang"], ergebnis(context)
    blatt = drucke(context, "Ergebnis AJS", 0)
    for i, summe in enumerate(soll["summe"]):
        z = next(z for z in zeilen(blatt) if str(11 + i) in z[:3])
        for wert in [summe] + [tanz[i] for tanz in soll["tanz"]]:
            assert "%d,%03d" % divmod(wert, 1000) in z, (wert, z)


@then("jeder Wertungsrichter hat nur seine Komponentengruppe gewertet")
def s(context):
    a = runde(context)["ajs"]
    assert sorted(a["gruppen"][0] + a["gruppen"][1]) == list(range(1, 13)) and [len(g) for g in a["gruppen"]] == [6, 6]
    for e in a["wertungen"]:
        assert len([x for x in e[3:] if x >= 0]) == (2 if a["tanzarten"][e[0]] == "solo" else 1), e


@then("nennt die Runde die Komponenten „{liste}“ der Regeldatei")
def s(context, liste):
    regeln = runde(context)["ajs"]["regeln"]
    assert [k["kuerzel"] for k in regeln["komponenten"]] == liste.split(", "), regeln["komponenten"]


@when("ich die Veranstaltung mit einem Turnier samt Ergebnissen von der WDSF hole")
def s(context):
    context.programm.tu("wdsfZugang", basis=wdsf(context).basis, token=WDSF_TOKEN)
    # Die Nummer, unter der der Nachbau sein erstes Turnier führt
    lade(context, 8, wdsfNummer="1000", wdsfZuordnung={"wettbewerb": 1000, "offizielle": [{"id": 9001 + i, "wertungsrichter": i + 1} for i in range(7)]}).ganz()
    melde_bei_wdsf(context)
    context.programm.tu("antworten", vorgabe=True)
    assert context.programm.tu("wdsfHochladen", turnier=0)["gesendet"] == 8
    wdsf(context).stelle(wettbewerbsangaben={"country": "AUT", "discipline": "Latin", "status": "Closed"})
    context.bericht = context.programm.tu("wdsfVeranstaltung", wettbewerb=0, ergebnisse=True)


@then("vergleicht das Programm die Plätze der WDSF mit seinen eigenen")
def s(context):
    assert context.bericht["verglichen"] == context.bericht["gleich"] == 8, context.bericht


# --- 7 Digitale Wertung ------------------------------------------------------------------

def gib_frei(context, r=0):
    """Speichern, weil die digitalen Bögen neben der Datei liegen; dann Server, PINs und Freigabe."""
    if not getattr(context, "digi_pfad", None):
        context.digi_pfad = os.path.join(context.ordner, "digital-%d.json" % len(os.listdir(context.ordner)))
    context.programm.tu("speichern", pfad=context.digi_pfad)
    context.programm.tu("oeffnen", pfad=context.digi_pfad)
    context.programm.tu("server")
    context.programm.tu("pins", turnier=0, frei=True)
    context.programm.tu("freigeben", turnier=0, runde=r)


@given("eine WDSF-Vorrunde mit {n:d} Paaren in {g:d} Gruppen auf den Geräten")
def s(context, n, g):
    lade(context, n, taenze=ZWEI_TAENZE).beginne().zur_wertung(gruppen=g)
    gib_frei(context)


@given("eine WDSF-Vorrunde mit {n:d} Paaren in {g:d} Gruppen auf den Geräten, Startnummer {nr:d} gilt als fehlend")
def s(context, n, g, nr):
    lade(context, n, taenze=ZWEI_TAENZE)
    fehlt(context, nr, "unentschuldigt")
    context.execute_steps("Angenommen die Vorrunde wird ausgelost")
    context.fahrt.weiter()
    gib_frei(context)


@given("eine WDSF-Endrunde mit {n:d} Paaren auf den Geräten")
def s(context, n):
    lade(context, n, taenze=ZWEI_TAENZE).beginne().zur_wertung()
    gib_frei(context)


def werte_fuer(r):
    """Ein gültiger Bogen: die ersten Paare angekreuzt oder Plätze nach Startnummer."""
    if r["art"] == "plaetze":
        eine = [i + 1 for i in range(len(r["startnummern"]))]
    else:
        eine = [1 if i < r["kreuzvorgabe"] else 0 for i in range(len(r["startnummern"]))]
    return [list(eine) for _ in r["taenze"]]


def sende_vom_netz(context, richter, aendere=None, **mehr):
    g = context.netz = netzgeraet(context, richter)
    r = g.runde()
    werte = werte_fuer(r)
    if aendere:
        aendere(werte)
    context.antwort = g.hole("POST", "runde/%s/absenden" % r["freigabe"], {
        "revision": 1, "werte": werte, "fest": [x["stand"] for x in r["taenze"]], "unterschrift": [[100, 100, 300, 150, 500, 90, 700, 160]], **mehr})
    if not aendere:
        assert context.antwort[0] == 200, context.antwort
    context.programm.tu("ablauf", turnier=0)


@when("Wertungsrichter B in einem Tanz {n:d} statt {v:d} Paare ankreuzt und absendet")
def s(context, n, v):
    def weniger(werte):
        werte[1] = [1 if i < n else 0 for i in range(len(werte[1]))]
    sende_vom_netz(context, "B", weniger, bestaetigt=True)


@when("Wertungsrichter B den ersten Platz zweimal vergibt und absendet")
def s(context):
    def doppelt(werte):
        werte[0][1] = 1
    sende_vom_netz(context, "B", doppelt, bestaetigt=True)


@when("Wertungsrichter B einen bestätigten Tanz an der Bedienung vorbei ändert")
def s(context):
    g = netzgeraet(context, "B")
    r = g.runde()
    werte = werte_fuer(r)
    fest = [r["taenze"][0]["stand"], 0]  # so meldet die Digi-Seite den bestätigten ersten Tanz
    pfad = "runde/%s/entwurf" % r["freigabe"]
    status, antwort = g.hole("PUT", pfad, {"revision": 1, "werte": werte, "fest": fest})
    assert status == 200, antwort
    werte[0][0], werte[0][-1] = 0, 1
    context.antwort = g.hole("PUT", pfad, {"revision": 2, "werte": werte, "fest": fest})


@then("weist der Turnierrechner die Wertung mit „{grund}“ ab")
def s(context, grund):
    status, antwort = context.antwort
    assert status in (409, 422) and antwort["fehler"] == grund, context.antwort


@given("Wertungsrichter B hat seine Wertung abgesendet")
def s(context):
    sende_vom_netz(context, "B")
    context.richter = "B"


@when("der Turnierrechner ausfällt und neu startet")
def s(context):
    context.vorher = runde(context)["wertungen"]
    context.programm.tu("neustart")


@then("ist die Wertung von Wertungsrichter B noch da")
def s(context):
    bogen = context.programm.tu("digiBoegen", turnier=0, runde=0, wr=2)
    assert bogen["abgesendet"] and bogen["unterschrift"] > 0, bogen
    w = runde(context)["wertungen"]
    assert w == context.vorher and [z[1] for z in w[0]] == [1] * 6 + [0] * 2, w


@given("Wertungsrichter A hat die Startnummern {liste} angekreuzt")
def s(context, liste):
    context.richter = "A"
    g = geraet(context, "A")
    g.beginne()
    g.kreuze_an(*nummern(liste))
    g.warte_auf("gesichert")


@when("sein Gerät ausfällt und er sich auf einem anderen anmeldet")
def s(context):
    context.geraete.pop("A").schliesse()
    from hilfen import pin
    g = context.geraete["A"] = Geraet(context.browser, context.programm.tu("server")["port"])
    g.anmelden(pin(context, "A"), uebernehmen=True)
    g.seite.locator(".kachel.an").first.wait_for(timeout=10000)  # es geht dort weiter, wo er war


@when("er das Kreuz bei Startnummer {weg:d} wegnimmt und Startnummer {hin:d} ankreuzt")
def s(context, weg, hin):
    geraet(context, "A").kreuze_an(weg, hin)


@then("sind dort die Startnummern {liste} angekreuzt")
def s(context, liste):
    assert geraet(context, "A").angekreuzt() == nummern(liste), geraet(context, "A").angekreuzt()


@when("Wertungsrichter A sein Gerät auf Englisch stellt")
def s(context):
    g = geraet(context, "A")
    g.seite.locator(".start").wait_for(timeout=10000)
    g.knopf("English").tap()
    g.beginne()


@then("zeigt es Turnier, Runde und Tänze auf Englisch")
def s(context):
    inhalt = geraet(context, "A").text()
    for wort in ("Adult Latin", "First round", "Samba", "Confirm dance"):
        assert wort.lower() in inhalt.lower(), (wort, inhalt)
    assert not DEUTSCH.search(inhalt), (DEUTSCH.findall(inhalt), inhalt)


@when("Wertungsrichter A alle Tänze am Tablet wertet")
def werte_am_tablet(context):
    g = geraet(context, "A")
    g.beginne()
    for _ in ZWEI_TAENZE:
        g.werte_tanz(11, 12, 13, 14, 15, 17)
        g.seite.wait_for_timeout(200)


@then("lässt sich die Wertung ohne Unterschrift nicht absenden")
def s(context):
    g = geraet(context, "A")
    knopf = g.seite.locator("#fuss .haupt")
    assert knopf.is_disabled() and "Unterschrift fehlt" in knopf.inner_text(), knopf.inner_text()


@when("er unterschreibt und absendet")
def sende_ab(context):
    g = geraet(context, "A")
    g.unterschreibe()
    g.tippe("Wertung absenden")
    g.seite.wait_for_timeout(700)
    if g.seite.locator("dialog button:visible, #dialog button:visible").count():
        g.seite.locator("dialog button:visible, #dialog button:visible", has_text="bsenden").first.tap()
    g.warte_auf("Wertung abgesendet")
    context.programm.tu("ablauf", turnier=0)


@when("Wertungsrichter A die Runde am Tablet wertet, unterschreibt und absendet")
def s(context):
    werte_am_tablet(context)
    sende_ab(context)


@then("stehen seine Kreuze in der Wertungstabelle des Turnierrechners")
def s(context):
    r = runde(context)
    for tanz in r["wertungen"]:
        assert [nr for nr, z in zip(r["startnummern"], tanz) if z[0] == 1] == [11, 12, 13, 14, 15, 17], tanz
        assert not any(any(z[1:]) for z in tanz), "Kreuze anderer Wertungsrichter"


@then("trägt der gedruckte Bogen seine Unterschrift")
def s(context):
    blatt = context.programm.tu("digiDruck", turnier=0)
    a = [x for x in blatt["abschnitte"] if "Erika Wertung" in text({"x": x})]
    assert a and any(x["unterschriebeneStriche"] > 0 for x in a), text(blatt)[:1200]


@when("Wertungsrichter A Startnummer {a:d} drei Merkpunkte und Startnummer {b:d} einen gibt")
def s(context, a, b):
    g = geraet(context, "A")
    g.beginne()
    for nr in (a, a, a, b):
        g.seite.locator('.merk[aria-label^="Nr. %d,"]' % nr).tap()
    g.seite.wait_for_timeout(1500)  # so lange, dass ein Entwurf längst gesendet wäre


@then("zeigt das Gerät bei Startnummer {a:d} drei und bei Startnummer {b:d} einen Merkpunkt")
def s(context, a, b):
    g = geraet(context, "A")
    for nr, n in ((a, 3), (b, 1)):
        feld = g.seite.locator('.merk[aria-label^="Nr. %d,"]' % nr)
        assert feld.get_attribute("aria-label").endswith(": %d" % n), feld.get_attribute("aria-label")


@then("keine der beiden ist angekreuzt")
def s(context):
    assert geraet(context, "A").angekreuzt() == []


@then("kein Merkpunkt ist an den Turnierrechner gegangen")
def s(context):
    g = geraet(context, "A")
    g.kreuze_an(11)  # jetzt geht ein Entwurf hinaus, auch darin steht kein Merkpunkt
    g.warte_auf("gesichert")
    entwuerfe = [i for u, i in g.gesendet if "/entwurf" in u]
    assert entwuerfe and not any("merk" in i for i in entwuerfe), entwuerfe


@when("Wertungsrichter A alle verlangten Kreuze bis auf eines setzt, Startnummer {nr:d} vormerkt und bestätigt")
def s(context, nr):
    g = geraet(context, "A")
    g.beginne()
    context.gekreuzt = [x for x in g.nummern() if x != nr][:runde(context)["zuQualifizieren"] - 1]
    g.kreuze_an(*context.gekreuzt)
    g.seite.locator('.merk[aria-label^="Nr. %d,"]' % nr).tap()
    g.tippe("Tanz bestätigen")


@then("fragt das Gerät nach Startnummer {nr:d}, ohne sie anzukreuzen")
def s(context, nr):
    g = geraet(context, "A")
    context.vorgemerkt = nr
    g.warte_auf("Vorgemerkt, noch ohne Kreuz: Nr. %d" % nr)
    assert g.angekreuzt() == context.gekreuzt, g.angekreuzt()


@then("erst „Mit Merkpunkten auffüllen“ kreuzt sie an")
def s(context):
    g = geraet(context, "A")
    g.tippe("Mit Merkpunkten auffüllen")
    g.seite.wait_for_timeout(300)
    assert sorted(g.angekreuzt()) == sorted(context.gekreuzt + [context.vorgemerkt]), g.angekreuzt()


@when("Wertungsrichter A den ersten Tanz öffnet")
def s(context):
    context.richter = "A"
    geraet(context, "A").beginne()


@when("er zu „{gruppe}“ geht")
def s(context, gruppe):
    geraet(context, "A").tippe(gruppe)


@then("zeigt das Gerät nur die Paare der {n:d}. Gruppe, aufsteigend")
def s(context, n):
    gelost = runde(context)["auslosung"]["gruppen"][0]
    ist = geraet(context, "A").nummern()
    assert len(gelost) == 2 and ist == sorted(gelost[n - 1]), (ist, gelost)


@when("Wertungsrichter A den ersten Tanz wertet und bestätigt")
def s(context):
    g = geraet(context, "A")
    g.beginne()
    assert g.tanz() == "Samba", g.tanz()
    g.werte_tanz(11, 12, 13, 14, 15, 16)


@then("zeigt das Gerät den nächsten Tanz")
def s(context):
    g = geraet(context, "A")
    g.seite.wait_for_timeout(200)
    assert g.tanz() == "Rumba", g.tanz()


@then("der erste Tanz lässt sich nicht mehr öffnen")
def s(context):
    g = geraet(context, "A")
    g.tippe("Start")
    zeile = g.seite.locator(".start").locator("li, tr, button, .tanzzeile", has_text=re.compile("Samba")).first
    assert "✓" in zeile.inner_text(), zeile.inner_text()
    zeile.tap(force=True)
    g.seite.wait_for_timeout(300)
    assert g.tanz() != "Samba" and not g.nummern(), (g.tanz(), g.nummern())


@then("nennt der Kopf „{a}“, „{b}“, „{c}“ und „{d}“")
def s(context, a, b, c, d):
    seite = geraet(context, "A").seite
    ist = [seite.locator(x).inner_text() for x in ("#kopfName", "#kopfTurnier", "#kopfRunde", "#kopfTanz")]
    assert ist == [a, b, c, d], ist


@then("steht auf dem Gerät „{inhalt}“")
def s(context, inhalt):
    assert inhalt in geraet(context, "A").text(), geraet(context, "A").text()


@when("er „{knopf}“ antippt")
def s(context, knopf):
    geraet(context, "A").tippe(knopf)


@then("verweigert das Gerät den nächsten Tanz mit „{grund}“")
def s(context, grund):
    g = geraet(context, "A")
    assert grund in g.dialog(), g.dialog()
    assert g.seite.locator("button:visible", has_text="Trotzdem").count() == 0
    g.tippe("Zurück zur Wertung")
    assert g.tanz() == "Samba", g.tanz()


@when("Wertungsrichter A Startnummer {nr:d} auf Platz {platz:d} setzt")
def s(context, nr, platz):
    g = geraet(context, "A")
    g.beginne()
    g.platzknopf(nr, platz).tap()


@then("ist Platz {platz:d} bei Startnummer {nr:d} nicht mehr wählbar")
def s(context, platz, nr):
    assert geraet(context, "A").platzknopf(nr, platz).is_disabled()


@then("der Tanz lässt sich noch nicht bestätigen")
def s(context):
    assert geraet(context, "A").knopf("Tanz bestätigen").is_disabled()


@when("Wertungsrichter A die Startnummern {a:d} und {b:d} beide auf Platz {platz:d} setzt und die übrigen auf Platz 1 bis 4")
def s(context, a, b, platz):
    g = geraet(context, "A")
    g.beginne()
    for nr, p in ((11, 1), (12, 2), (13, 3), (14, 4), (a, platz), (b, platz)):
        g.platzknopf(nr, p).tap()
    g.tippe("Tanz bestätigen")


@then("fragt das Gerät vor der Bestätigung nach")
def s(context):
    assert "Platz 6 für 2 Paare" in geraet(context, "A").dialog(), geraet(context, "A").dialog()


@then("nach der Bestätigung zeigt es den nächsten Tanz")
def s(context):
    g = geraet(context, "A")
    g.tippe("Trotzdem bestätigen")
    g.seite.wait_for_timeout(200)
    assert g.tanz() == "Rumba", g.tanz()


def melde_paar(context, nr, aufnehmen):
    context.programm.tu("antworten", vorgabe=aufnehmen)
    g = geraet(context, "A")
    g.beginne()
    assert nr not in g.nummern()
    g.tippe("Paar fehlt")
    g.seite.locator(".paarnummer").fill(str(nr))
    g.tippe("Melden")
    g.warte_auf("ist gemeldet")
    context.programm.tu("ablauf", turnier=0)


@when("Wertungsrichter A das fehlende Paar {nr:d} meldet und der Auswerter es aufnimmt")
def s(context, nr):
    melde_paar(context, nr, True)


@when("Wertungsrichter A das fehlende Paar {nr:d} meldet und der Auswerter ablehnt")
def s(context, nr):
    melde_paar(context, nr, False)


@then("steht Startnummer {nr:d} auf den Geräten von Wertungsrichter A und B")
def s(context, nr):
    g = geraet(context, "A")
    g.tippe("Zurück zur Wertung")
    g.warte_auf("8 Paare")  # die Runde beginnt mit dem neuen Paar noch einmal auf der Startseite
    g.beginne()
    assert nr in g.nummern(), g.nummern()
    assert nr in netzgeraet(context, "B").runde()["startnummern"]


@then("zeigt das Gerät die Prüfsumme nach der Vorschrift der WDSF")
def s(context):
    ist = geraet(context, "A").seite.locator(".pruefsumme.gross").inner_text()
    assert int(re.findall(r"\d+", ist)[-1]) == pruefsumme(context, 0, 0), (ist, pruefsumme(context, 0, 0))


@then("der Turnierrechner kommt auf dieselbe Prüfsumme")
def s(context):
    soll = pruefsumme(context, 0, 0)
    assert context.programm.tu("pruefsumme", turnier=0, runde=0, wr=1)["pruefsumme"] == soll
    assert context.programm.tu("digiBoegen", turnier=0, runde=0, wr=1)["pruefsumme"] == soll


@when("er sich auf einem anderen Gerät anmeldet")
def s(context):
    context.zweites = netzgeraet(context, "B", "zweitgeraet")


@then("bekommt er dort die Prüfsumme seiner Vorrunde")
def s(context):
    liste = context.zweites.hole("GET", "auftrag")[1]["pruefsummen"]
    assert [(x["runde"], x["zahl"]) for x in liste] == [(0, pruefsumme(context, 0, 1))], liste


@then("auf dem Turnierrechner ist die Prüfsumme nur verschlüsselt gespeichert")
def s(context):
    zahl = pruefsumme(context, 0, 1)
    ablage = json.load(open(context.digi_pfad.rsplit(".", 1)[0] + ".digi", encoding="utf-8"))
    summen = [x for x in ablage["summen"] if x["wr"] == 2]
    assert len(summen) == 1 and summen[0]["salz"] and len(summen[0]["daten"]) > 20, ablage["summen"]
    # Weder in der Ablage noch im Protokoll noch in der Veranstaltung steht die Zahl für sich.
    for pfad in glob.glob(context.digi_pfad.rsplit(".", 1)[0] + ".*"):
        if os.path.isfile(pfad):
            inhalt = open(pfad, encoding="utf-8").read()
            assert not re.search(r"[:\[,\s\"]0*%d[,\]}\s\"]" % zahl, inhalt), "Prüfsumme %d im Klartext in %s" % (zahl, pfad)

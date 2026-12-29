"""Vor dem Turniertag: „Turnier → Veranstaltung prüfen …“."""
import copy

from behave import given, step, then, when

import modell

PAAR, SOLO = "Hgr. D Standard", "Solo Hgr. Standard"


def zwei_turniere():
    """Das Paarturnier von modell.py und dahinter ein Solo mit eigenen Startern."""
    v = modell.veranstaltung(6)
    solo = copy.deepcopy(v["turniere"][0])
    solo.update(id=8, titel=SOLO, wettbewerbsart="SoloStdLat", uhrzeit="16:00", turnierNummer="9002")
    for i, m in enumerate(solo["meldungen"]):
        m.update(starter=101 + i, startnummer=31 + i)
        s = modell.paar(20 + i, False)
        s.pop("partner")
        s.update(id=101 + i, art="einzel")
        s["partnerin"]["dtvId"] = "DE2%08d" % (501 + i)
        v["starter"].append(s)
    v["turniere"].append(solo)
    return v


def fehler(context):
    return [b for b in context.pruefung["befunde"] if b["art"] == "Fehler"]


def paarturnier(tue):
    def aendere(context):
        context.programm.aendere(lambda v: tue(v["turniere"][0]))
    return aendere


FAELLE = {
    "ist eine Startnummer doppelt": lambda t: t["meldungen"][1].update(startnummer=t["meldungen"][0]["startnummer"]),
    "fehlt eine Startnummer": lambda t: t["meldungen"][1].update(startnummer=0),
    "ist ein Paar zweimal gemeldet": lambda t: t["meldungen"][1].update(starter=t["meldungen"][0]["starter"]),
    "gibt es nur zwei Wertungsrichter": lambda t: t.update(wertungsrichter=[1, 2]),
    "fehlt der Turnierleiter": lambda t: t["rollen"].pop("turnierleiter"),
    "liegt das Datum nach der Veranstaltung": lambda t: t.update(datum="2027-03-20"),
}


@given("eine Veranstaltung mit einem Paarturnier und einem Solo, alles vollständig")
def s(context):
    context.programm.lade(zwei_turniere())


@given("das Solo ist als Paarturnier angelegt")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][1].update(wettbewerbsart="Einzel"))


@given("beim Paarturnier {fall}")
def s(context, fall):
    paarturnier(FAELLE[fall])(context)


@given("das Paarturnier hat schon begonnen")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][0].update(ablauf={"zustand": "laeuft", "schritt": "checkin"}))


@when("ich die Wettbewerbsart berichtige")
def s(context):
    context.programm.aendere(lambda v: v["turniere"][1].update(wettbewerbsart="SoloStdLat"))


@step("ich habe die Veranstaltung geprüft")
@step("ich die Veranstaltung prüfe")
def s(context):
    context.vorher = context.programm.stand()
    context.pruefung = context.programm.tu("pruefung")


@then("meldet die Prüfung keinen Fehler")
def s(context):
    assert not fehler(context), fehler(context)


@then("die Prüfung nennt als Umfang „{turniere}“ und „{meldungen}“")
def s(context, turniere, meldungen):
    umfang = [z["umfang"] for z in context.pruefung["umfang"]]
    assert turniere in context.pruefung["stand"] and meldungen in umfang, context.pruefung


@then("der Zeitplan gilt als nicht geprüft")
def s(context):
    z = next(z for z in context.pruefung["umfang"] if z["was"].startswith("Zeitplan"))
    assert z["ergebnis"] == "nicht geprüft" and "Kein Zeitplan" in z["was"], z


@then("steht beim {turnier} der Fehler „{text}“")
def s(context, turnier, text):
    titel = {"Solo": SOLO, "Paarturnier": PAAR}[turnier]
    assert [b for b in fehler(context) if b["turnier"] == titel and text in b["text"]], context.pruefung["befunde"]
    context.befund = text


@when("ich diesen Befund anklicke")
def s(context):
    context.pruefung = context.programm.tu("pruefung", klick=context.befund)


@then("ist „{stelle}“ offen und die Prüfung noch zu sehen")
def s(context, stelle):
    assert context.pruefung["offen"] == stelle and context.pruefung["sichtbar"], (context.pruefung["offen"], stelle)


@then("an der Veranstaltung hat sich nichts geändert")
def s(context):
    assert context.programm.stand() == context.vorher

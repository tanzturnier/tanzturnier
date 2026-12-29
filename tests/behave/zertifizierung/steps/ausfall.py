"""Ausfall und Tausch von Wertungsrichtern, bis zum Hochladen bei der WDSF."""
from behave import given, step, then, when

import modell
import wdsfdaten
from hilfen import WDSF_TOKEN, drucke, text, turnier, wdsf


def lade(context, richter, **mehr):
    """`richter` im Gericht, einer mehr in der Liste."""
    context.v = modell.veranstaltung(8, richter=richter + 1, wertungsrichter=list(range(1, richter + 1)), **mehr)
    if not mehr.get("wdsf"):
        context.v["turniere"][0]["rollen"].pop("chairman")
    context.programm.lade(context.v)
    context.fahrt = modell.Fahrt(context.programm)
    context.fahrt.beginne()


@given("ein laufendes DTV-Turnier ohne Chairperson, Wertungsrichter F steht als Ersatz bereit")
def s(context):
    lade(context, 5)
    context.fahrt.zur_wertung()


@given("die Endrunde eines WDSF-Turniers steht zur Wertung an, Wertungsrichter H steht als Ersatz bereit")
def s(context):
    lade(context, 7, wdsf=True)
    context.fahrt.zur_wertung()
    context.fahrt.werte_kreuze(6)
    context.fahrt.naechste_runde(6)
    context.fahrt.zur_wertung()


def ausfall(context, wer, **mehr):
    context.programm.tu("antworten", vorgabe=True)
    context.ausfall = context.programm.tu("wrAusfall", turnier=context.T, wer=wer, **mehr)


@when("Wertungsrichter {wer} ohne Ersatz ausfällt")
def s(context, wer):
    ausfall(context, wer)


@when("ich für Wertungsrichter {wer} den Ersatz {neu} einsetze, ohne zu sagen, wer entschieden hat")
def s(context, wer, neu):
    ausfall(context, wer, ersatz=neu)
    assert not context.ausfall["angenommen"], context.ausfall


@when("ich für Wertungsrichter {wer} den Ersatz {neu} einsetze, entschieden von „{name}“")
def s(context, wer, neu, name):
    ausfall(context, wer, ersatz=neu, entschieden=name)
    assert context.ausfall["angenommen"], context.programm.fragen


@then("warnt der Dialog, dass keine Chairperson benannt ist")
def s(context):
    assert "Chairperson" in context.ausfall["warnung"], context.ausfall


@then("warnt der Dialog nicht vor einer anderen Zahl bei der WDSF")
def s(context):
    assert not context.ausfall["zahlWarnung"], context.ausfall


@then("schlägt der Dialog zuerst den Ersatz vor und warnt vor einer anderen Zahl bei der WDSF")
def s(context):
    assert context.ausfall["ersatzVorgewaehlt"] and "WDSF" in context.ausfall["zahlWarnung"], context.ausfall


@step("ist das Wertungsgericht „{gericht}“")
@step("das Wertungsgericht ist „{gericht}“")
def s(context, gericht):
    ist = [chr(64 + i) for i in turnier(context)["wertungsrichter"]]
    assert ", ".join(ist) == gericht, ist


@then("der Turnierbericht nennt „{a}“ und „{b}“")
def s(context, a, b):
    bericht = text(drucke(context, "Turnierbericht"))
    assert a in bericht and b in bericht, bericht


@when("ich die Endrunde werte und das Ergebnis an die WDSF sende")
def s(context):
    context.fahrt.werte_plaetze()
    context.fahrt.weiter()
    w = wdsf(context)
    w.stelle(teilnehmer=wdsfdaten.teilnehmer(context.v), offizielle=wdsfdaten.offizielle(context.v),
             wettbewerbsangaben={"country": "AUT"}, leeren=True)
    context.programm.tu("wdsfZugang", basis=w.basis, token=WDSF_TOKEN)
    context.programm.tu("antworten", vorgabe=True)
    context.upload = context.programm.tu("wdsfHochladen", turnier=context.T)
    assert context.upload["gesendet"] == 8 and not context.upload["meldungen"], context.upload


@step("hat die WDSF in Runde „{runde}“ Wertungen von „{gericht}“")
@step("die WDSF hat in Runde „{runde}“ Wertungen von „{gericht}“")
def s(context, runde, gericht):
    ist = {chr(65 + x["adjudicator"] - 9001) for t in wdsf(context).stand()["teilnehmer"] for r in t["rounds"] if r["name"] == runde
           for tanz in r["dances"] for x in tanz["scores"]}
    assert ", ".join(sorted(ist)) == gericht, sorted(ist)


@then("die Vorschau nennt Wertungsrichter {wer} als ausgefallen und weiter gemeldet")
def s(context, wer):
    zeilen = [z for z in context.upload["vorschau"].splitlines() if "ohne Ersatz ausgefallen" in z]
    assert len(zeilen) == 1 and "Wertungsrichter %s " % wer in zeilen[0] and "gemeldet" in zeilen[0], context.upload["vorschau"]


@then("die Vorschau nennt keinen Wertungsrichter als ausgefallen")
def s(context):
    assert "ausgefallen" not in context.upload["vorschau"], context.upload["vorschau"]

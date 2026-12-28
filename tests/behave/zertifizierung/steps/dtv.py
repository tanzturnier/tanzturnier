"""Schritte zu den Zertifizierungsanforderungen des DTV."""
import datetime
import json
import os

from behave import given, step, then, when

import esvdaten
import modell
from hilfen import ESV, drucke, esv, netzgeraet, text, turnier, zeile_mit, zeilen
from unterbau import Attrappe


# --- Hilfen -------------------------------------------------------------------

def zugang(context, attrappe, adresse=None):
    return context.programm.roh("esvZugang", basis=adresse or attrappe.basis, benutzer=ESV[0], kennwort=ESV[1], token=ESV[2], fassung="2.0.0")


def lege_an(context):
    esvdaten.aendere_turniere(context, esvdaten.richter())
    a = zugang(context, esv(context))
    assert a["gespeichert"], a
    esv(context).stelle(leeren=True)
    context.hinweise = context.programm.tu("esvVeranstaltung")["hinweise"]


def turniername(t):
    teile = ["Formation"] if t["wettbewerbsart"] == "Formation" else []
    return " ".join(teile + [t["startgruppe"], t["startklasse"], t["turnierart"]])


def turnierindex(v, name):
    return next(i for i, t in enumerate(v["turniere"]) if turniername(t) == name)


def starter(v, nachname):
    return next((s for s in v["starter"] if nachname in (s["partner"]["nachname"], s["partnerin"]["nachname"], s.get("teamname"))), None)


def meldung(v, turnier, nachname):
    s = starter(v, nachname)
    return next((m for m in v["turniere"][turnierindex(v, turnier)]["meldungen"] if s and m["starter"] == s["id"]), None)


def startbuch(v, nachname, art):
    return next(b for b in starter(v, nachname)["startbuch"] if b["turnierart"] == art)


def sende(context, turnier=None, fassung=None):
    """Ergebnis senden; die Rückfrage vor dem Senden wird bejaht."""
    esv(context).stelle(leeren=True)
    context.programm.tu("antworten", vorgabe=True)
    context.antwort = context.programm.tu("esvSenden", turnier=context.T if turnier is None else turnier,
                                          fassung=fassung or context.daten.get("fassung", "2.0.0"))
    context.gesendet = esv(context).stand()


def ergebnis(context):
    assert context.antwort["ok"], (context.antwort, context.programm.fragen)
    return context.gesendet["rumpf"]


def starter_im_ergebnis(context, nummer):
    return next(s for s in ergebnis(context)["starter"] if s["startNr"] == nummer)


def fahrt(context, turnier=0):
    return modell.Fahrt(context.programm, turnier)


def schliesse_ab(context, turnier):
    def tue(v):
        v["turniere"][turnier]["ablauf"]["zuschauer"] = 80
    context.programm.aendere(tue)
    context.programm.tu("abschliessen", turnier=turnier)


# --- 1 Datenaustausch ------------------------------------------------------------

@given("eine Veranstaltung aus der ESV")
def s(context):
    lege_an(context)


@given("der Zugang zur ESV ist eingerichtet")
def s(context):
    assert zugang(context, esv(context))["gespeichert"]
    esv(context).stelle(leeren=True)


@given("eine von Hand angelegte Veranstaltung mit der Turniernummer {nr}")
def s(context, nr):
    context.programm.lade(modell.veranstaltung(8, turnierNummer=nr))


@then("hat das Turnier „{name}“ die ESV-Nummer {nr}")
def s(context, name, nr):
    v = context.programm.stand()
    t = v["turniere"][turnierindex(v, name)]
    assert t["turnierNummer"] == nr and t["ausEsv"], t


@then("die ESV wurde gefragt: {anfrage}")
@then("hat die ESV auch die Anfrage {anfrage} bekommen")
def s(context, anfrage):
    assert anfrage in esv(context).stand()["anfragen"], esv(context).stand()["anfragen"]


@when("ich die Startliste aus der ESV aktualisiere")
def s(context):
    context.antwort = context.programm.roh("esvStartliste")


@then("lehnt das Programm ab")
def s(context):
    assert context.antwort.get("fehler"), context.antwort


@then("die ESV hat keine Anfrage bekommen")
def s(context):
    assert esv(context).stand()["anfragen"] == [], esv(context).stand()["anfragen"]


@given("das Turnier ist gelaufen und abgeschlossen")
def s(context):
    fahrt(context, context.T).ganz()
    schliesse_ab(context, context.T)


@given("das Turnier „{name}“ ist gelaufen und abgeschlossen")
def s(context, name):
    i = turnierindex(context.programm.stand(), name)
    fahrt(context, i).ganz()
    schliesse_ab(context, i)


@when("ich das Ergebnis an die ESV sende")
def s(context):
    sende(context)


@when("ich das Ergebnis von Turnier {nr} an die ESV sende")
def s(context, nr):
    v = context.programm.stand()
    sende(context, next(i for i, t in enumerate(v["turniere"]) if t["turnierNummer"] == nr))


@then("ist nichts gesendet")
def s(context):
    assert not context.antwort["ok"], context.antwort
    assert context.gesendet["endergebnisse"] == 0


@when("ich das Turnier „{name}“ dupliziere")
def s(context, name):
    context.kopie = context.programm.tu("duplizieren", turnier=turnierindex(context.programm.stand(), name))["turnier"]


@when("ich das Ergebnis der Kopie an die ESV sende")
def s(context):
    sende(context, context.kopie)
    assert context.gesendet["anfragen"] == [], context.gesendet


@given("in der ESV heißt „{alt}“ jetzt „{neu}“")
def s(context, alt, neu):
    def tue(o):
        for p in esvdaten.starter(o, alt)["personen"]:
            if p["nachname"] == alt:
                p["nachname"] = neu
    esvdaten.aendere_startliste(context, tue)


@then("gibt es im Programm den Nachnamen „{name}“")
def s(context, name):
    assert "fehler" not in context.antwort, context.antwort
    assert starter(context.programm.stand(), name)


@then("es gibt im Programm keinen Nachnamen „{name}“")
def s(context, name):
    assert starter(context.programm.stand(), name) is None


@then("ist der gespeicherte Meldestand {status:d}")
def s(context, status):
    assert context.programm.stand()["esv"]["status"] == status, context.programm.stand()["esv"]


@when("der Meldestand in der ESV auf {status:d} wechselt")
def s(context, status):
    esvdaten.aendere_startliste(context, lambda o: o.update(status=status))


@given("die Veranstaltung beginnt in {tage:d} Tagen und dauert {dauer:d} Tage")
def s(context, tage, dauer):
    von = datetime.date.today() + datetime.timedelta(days=tage)

    def tue(v):
        v["datumVon"], v["datumBis"] = von.isoformat(), (von + datetime.timedelta(days=dauer - 1)).isoformat()
        for t in v["turniere"]:
            t["datum"] = von.isoformat()
    context.programm.aendere(tue)


@given("der gespeicherte Meldestand ist {status:d}")
def s(context, status):
    context.programm.aendere(lambda v: v["esv"].update(status=status))


@when("ich die Veranstaltung öffne")
def s(context):
    context.programm.tu("esvMeldestand")


@then("erscheint {ob} Warnung zum Meldestand")
def s(context, ob):
    hat = any("Meldestand" in f or "Startliste" in f for f in context.programm.fragen)
    assert hat == (ob == "eine"), context.programm.fragen


@then("steht „{name}“ im Turnier „{turnier}“ als abgemeldet")
def s(context, name, turnier):
    assert "fehler" not in (getattr(context, "antwort", None) or {}), context.antwort
    assert meldung(context.programm.stand(), turnier, name)["status"] == "abgemeldet"


@given("ich melde „{name}“ im Turnier „{turnier}“ ab")
def s(context, name, turnier):
    context.programm.aendere(lambda v: meldung(v, turnier, name).update(status="abgemeldet"))


@then("ist „{name}“ im Turnier „{turnier}“ nicht gemeldet")
def s(context, name, turnier):
    assert meldung(context.programm.stand(), turnier, name) is None


@given("die ESV setzt für „{name}“ in Turnier {nr:d} eine Startsperre")
def s(context, name, nr):
    def tue(o):
        for m in esvdaten.starter(o, name)["meldungen"]:
            if m["turnierId"] == nr:
                m["startsperre"] = True
    esvdaten.aendere_startliste(context, tue)


@given("die ESV führt für „{name}“ in Standard eine Verwarnung wegen Schrittbegrenzung")
def s(context, name):
    def tue(o):
        for b in esvdaten.starter(o, name)["startbuch"]:
            b["flags"]["verwarnungSchrittbegrenzung"] = b["turnierart"] == "Std"
    esvdaten.aendere_startliste(context, tue)


@then("ist „{name}“ in {art} wegen Schrittbegrenzung verwarnt")
def s(context, name, art):
    assert startbuch(context.programm.stand(), name, art).get("verwarnungSchritt") is True


@then("„{name}“ ist in {art} nicht wegen Schrittbegrenzung verwarnt")
def s(context, name, art):
    assert not startbuch(context.programm.stand(), name, art).get("verwarnungSchritt")


@then("hat „{name}“ laut Startbuch in {art} die Klasse {klasse}")
@then("„{name}“ hat laut Startbuch in {art} die Klasse {klasse}")
def s(context, name, art, klasse):
    assert startbuch(context.programm.stand(), name, art)["startklasse"] == klasse


def stammdaten(context, name):
    return context.programm.tu("stammdaten", turnier=0, starter=starter(context.programm.stand(), name)["id"])


@then("lassen sich der Name des Starters „{name}“ und die Turniernummer nicht ändern")
def s(context, name):
    a = stammdaten(context, name)
    assert not a["nachnameFrei"] and not a["turniernummerFrei"], a


@then("lassen sich der Name des Starters „{name}“ und die Turniernummer ändern")
def s(context, name):
    a = stammdaten(context, name)
    assert a["nachnameFrei"] and a["turniernummerFrei"], a


@then("bei den Wertungsrichtern sind Name und Verein gesperrt")
def s(context):
    a = context.programm.tu("stammdaten", turnier=0, starter=1)["richterFrei"]
    assert a["Name"] is False and a["Verein"] is False, a


@then("auf dem Rechner ist kein Name eines Lizenzträgers im Klartext gespeichert")
def s(context):
    a = context.programm.tu("esvLizenztraeger", wert="DE100000001")
    bestand = bytes.fromhex(a["bestand"])
    assert len(bestand) > 100, "kein Bestand auf dem Rechner"
    assert "Ahorn" in a["ergebnis"], a["ergebnis"]
    for name in (b"Ahorn", b"Tanne", b"Buche", b"DE1000"):
        assert name not in bestand


@when("ich den Lizenzträger „{wert}“ suche")
def s(context, wert):
    context.suche = context.programm.tu("esvLizenztraeger", wert=wert)["ergebnis"]


@then("zeigt die Suche „{inhalt}“")
def s(context, inhalt):
    assert inhalt in context.suche, context.suche


@then("die Suche zeigt nicht „{inhalt}“")
def s(context, inhalt):
    assert inhalt not in context.suche, context.suche


@given("ein Funktionär {ob} Turnierleiterlizenz")
def s(context, ob):
    context.funktionaer = 99

    def tue(v):
        vorlage = dict(v["funktionaere"][0], id=99, name="Lina Leitung", verbandsId="DE100000099", funktion="")
        vorlage["esvLizenzen"] = dict(vorlage["esvLizenzen"], lizenzen=["TL"] if ob == "mit" else ["WR-C"])
        v["funktionaere"].append(vorlage)
    context.programm.aendere(tue)


@when("ich diesen Funktionär als {rolle} eintrage")
def s(context, rolle):
    context.programm.tu("leitung", turnier=0, rolle=rolle, funktionaer=context.funktionaer)


@then("warnt das Programm vor der fehlenden Turnierleiterlizenz")
def s(context):
    assert any("Lina Leitung" in f and "izenz" in f for f in context.programm.fragen), context.programm.fragen


@then("warnt das Programm nicht")
def s(context):
    assert context.programm.fragen == [], context.programm.fragen


@given("ein ESV-Turnier mit {n:d} Paaren über Schnittstelle {fassung}")
def s(context, n, fassung):
    esvdaten.aendere_startliste(context, esvdaten.melde_paare(n, 9001))
    lege_an(context)
    context.daten["fassung"] = fassung


@then("ist das Ergebnis gesendet und die Antwort der ESV wird angezeigt")
def s(context):
    ergebnis(context)
    assert "Von der ESV angenommen" in context.antwort["status"], context.antwort


def ist_endergebnis(context):
    r = ergebnis(context)
    return r["endergebnis"] if context.daten.get("fassung", "2.0.0") == "2.0.0" else bool(context.gesendet["pruefsumme"])


@then("die ESV hat ein Endergebnis zu Turnier {nr} bekommen")
@then("hat die ESV ein Endergebnis zu Turnier {nr} bekommen")
def s(context, nr):
    assert ist_endergebnis(context), context.gesendet
    assert context.gesendet["anfragen"][0] == "POST /api/v1/ergebnis/" + nr, context.gesendet["anfragen"]
    assert context.gesendet["endergebnisse"] == 1


@then("die ESV hat ein Zwischenergebnis zu Turnier {nr} bekommen")
def s(context, nr):
    assert ergebnis(context)["endergebnis"] is False
    assert context.gesendet["anfragen"] == ["POST /api/v1/ergebnis/" + nr], context.gesendet["anfragen"]
    assert context.gesendet["endergebnisse"] == 0


@then("die Tänze stehen in der Reihenfolge des Turniers")
def s(context):
    kuerzel = {"Langsamer Walzer": "LW", "Tango": "TG", "Slowfox": "SF", "Quickstep": "QU"}
    assert ergebnis(context)["taenze"] == [kuerzel[t] for t in turnier(context)["taenze"]], ergebnis(context)["taenze"]


@then("Platz {a:d} hat Startnummer {nr:d} und Platz {b:d} hat Startnummer {nr2:d}")
def s(context, a, nr, b, nr2):
    for platz, nummer in ((a, nr), (b, nr2)):
        e = starter_im_ergebnis(context, nummer)["ergebnis"]
        assert e["platzGesamtVon"] == platz == e["platzGesamtBis"], e


@given("die ESV antwortet mit Fehler {code:d}")
def s(context, code):
    esv(context).stelle(antworteMit=code)


@then("der Status nennt den Grund der ESV: „{grund}“")
def s(context, grund):
    assert grund in context.antwort["status"], context.antwort


@given("die Vorrunde ist gewertet und die Endrunde angelegt")
def s(context):
    f = fahrt(context).beginne()
    f.zur_wertung()
    f.werte_kreuze(6)
    f.naechste_runde(6)


@given("das Turnier stammt als Nummer {nr} aus der ESV und ist abgeschlossen")
def s(context, nr):
    def tue(v):
        v["turniere"][context.T].update(turnierNummer=nr, ausEsv=True)
    context.programm.aendere(tue)
    context.programm.tu("abschliessen", turnier=context.T)
    schliesse_ab(context, context.T)


@then("jeder Starter hat bei der ESV seine Punktsumme aus der Rechentabelle")
def s(context):
    r = ergebnis(context)
    assert [(x["runde"], x["typ"]) for x in r["ablauf"]] == [("F", "JS")], r["ablauf"]
    ist = [starter_im_ergebnis(context, 11 + i)["wertung"] for i in range(6)]
    assert ist == [[summe / 1000] for summe in context.fall["erwartet_regel"]["summe"]], ist
    assert not r["endrundentabellen"] and not r["skatingtabellen"], r


@given("die nächste Runde ist ein Hoffnungslauf ohne die Besten der Vorrunde")
def s(context):
    f = fahrt(context).beginne()
    f.zur_wertung()
    f.werte_kreuze(4)
    f.weiter()
    context.programm.tu("schnitt", turnier=0, paare=4)
    f.trage_ein(lambda t, r: r.update(schnittBegruendung="Hoffnungslauf"))
    f.weiter()

    def tue(v):
        # Die vier Besten sind gesetzt, die übrigen tanzen noch einmal; Hoffnungsläufe kommen nur aus Importen.
        v["turniere"][0]["runden"][1].update(art="vorrunde", startnummern=[5, 6, 7, 8], wertungen=[])
    context.programm.aendere(tue)


@then("das Programm nennt als Grund „{grund}“")
def s(context, grund):
    sperre = context.programm.tu("esvSperre", turnier=context.T)["sperre"]
    assert grund in sperre, sperre


@then("die ESV hat kein Ergebnis bekommen")
def s(context):
    assert context.gesendet["anfragen"] == [], context.gesendet["anfragen"]


@then("ist der Upload nicht gesperrt")
def s(context):
    assert context.programm.tu("esvSperre", turnier=context.T)["sperre"] == ""


@given("das Turnier „{name}“ fällt aus")
def s(context, name):
    context.programm.tu("turnierAusfallen", turnier=turnierindex(context.programm.stand(), name))


@given("das Turnier „{name}“ ist am Folgetag")
def s(context, name):
    def tue(v):
        v["turniere"][turnierindex(v, name)]["datum"] = v["datumBis"] = "2027-03-14"
    context.programm.aendere(tue)


@given("das Turnier „{name}“ fällt am Folgetag aus")
def s(context, name):
    context.execute_steps("Angenommen das Turnier „%s“ ist am Folgetag\nUnd das Turnier „%s“ fällt aus" % (name, name))


@when("ich die ausgefallenen Turniere melde")
def s(context):
    esv(context).stelle(leeren=True)
    context.programm.tu("antworten", vorgabe=True)
    context.antwort = context.programm.tu("esvAusfaelle")
    context.gesendet = esv(context).stand()


@then("verweigert das Programm die Ausfallmeldung ohne Programmlizenz")
def s(context):
    a = context.antwort
    assert a["danach"] == len(a["offen"]) == 1 and "Programmlizenz mit dem Modul DTV" in a["meldung"], a


@then("nennt das Programm beide Turniere mit ihrem Tag")
def s(context):
    offen = context.antwort["offen"]
    assert len(offen) == 2 and "13.03.2027" in offen[0] and "D Standard" in offen[0] and "14.03.2027" in offen[1] and "C Latein" in offen[1], offen


@then("die ESV hat Ausfallmeldungen zu den Turnieren {a} und {b} bekommen")
def s(context, a, b):
    assert context.gesendet["anfragen"] == ["POST /api/v1/ausgefallen/" + a, "POST /api/v1/ausgefallen/" + b], context.gesendet


@then("die ESV hat eine Ausfallmeldung zu Turnier {nr} bekommen")
def s(context, nr):
    assert "POST /api/v1/ausgefallen/" + nr in context.gesendet["anfragen"], context.gesendet["anfragen"]


@then("es ist kein Ausfall mehr offen")
def s(context):
    assert context.antwort["danach"] == 0, context.antwort


@then("fragt das Programm nach den ausgefallenen Turnieren")
def s(context):
    assert context.antwort["ok"] and context.gesendet["endergebnisse"] == 1, context.antwort
    assert any("usgefallene Turniere" in f or "Ausfall" in f for f in context.programm.fragen), context.programm.fragen


@then("hat die ESV keinen Wertungsrichterzettel bekommen")
def s(context):
    ergebnis(context)
    assert not [a for a in context.gesendet["anfragen"] if "wrzettel" in a], context.gesendet["anfragen"]


@when("ich den Zugang zur ESV eintrage, prüfe und speichere")
def s(context):
    context.antwort = zugang(context, esv(context))


@then("nimmt die ESV die Zugangsdaten an")
def s(context):
    assert context.antwort["gespeichert"] and "nimmt Zugangsdaten" in context.antwort["meldung"], context.antwort


@then("in den gespeicherten Einstellungen stehen weder Kennwort noch Kennschlüssel")
def s(context):
    klar = json.dumps(context.antwort["einstellungen"])
    assert "esvNetz/adresse" in klar, klar
    assert ESV[1] not in klar and ESV[2] not in klar, klar


# --- 2 Turnierverwaltung -------------------------------------------------------------

def kombiniert(context, vorlage, felder_a, felder_b, meldungen):
    """Zwei Turniere nach der Vorlage, 9001 und 9002, mit je vier Startern zusammen gelaufen."""
    def turniere(o):
        muster = next(t for t in o["turniere"] if t["id"] == vorlage)
        o["turniere"] = [dict(muster, id=9001 + i, **felder) for i, felder in enumerate((felder_a, felder_b))]
    esvdaten.aendere_turniere(context, turniere)
    esvdaten.aendere_startliste(context, meldungen)
    lege_an(context)
    context.programm.tu("kombinieren", turnier=0, mit=1)


@given("zwei ESV-Turniere, Jugend D und Hauptgruppe D, kombiniert gelaufen")
def s(context):
    kombiniert(context, 9001, {"startgruppe": "Hgr"}, {"startgruppe": "Jug"},
               esvdaten.melde_paare(8, 9001, 9002, gruppen=("Hgr", "Jug")))
    fahrt(context).ganz()
    schliesse_ab(context, 0)


@given("zwei ESV-Turniere der Art „FormationJMC“, Jugend und Hauptgruppe, kombiniert gelaufen")
def s(context):
    kombiniert(context, 9004, {"startgruppe": "Hgr"}, {"startgruppe": "Jug"}, esvdaten.melde_teams(8, 9001, 9002, vorlage=80002))
    fahrt(context).beginne().mit_finalen()
    schliesse_ab(context, 0)


@given("zwei ESV-Turniere, Solo männlich und Solo weiblich, kombiniert gelaufen")
def s(context):
    kombiniert(context, 9005, {"wettbewerbsart": "SoloMaennlich"}, {"wettbewerbsart": "SoloWeiblich"}, esvdaten.melde_solisten(8, 9001, 9002))
    fahrt(context).beginne().mit_finalen()
    schliesse_ab(context, 0)


@then("nennt das Ergebnis das kombinierte Turnier {nr:d}")
def s(context, nr):
    assert ergebnis(context)["kombiniertMit"] == nr, ergebnis(context).get("kombiniertMit")


@then("jeder Starter hat einen Platz im Gesamtfeld und einen Platz im eigenen Turnier")
def s(context):
    liste = ergebnis(context)["starter"]
    assert len(liste) == 4, len(liste)
    for x in liste:
        e = x["ergebnis"]
        assert e["platzGesamtVon"] and e["platzGesamtBis"] and e["platzTurnierVon"] and e["platzTurnierBis"], x


@then("jeder Starter ist mit der Startgruppe „{gruppe}“ gemeldet")
def s(context, gruppe):
    assert {x["startgruppe"] for x in ergebnis(context)["starter"]} == {gruppe}, [x["startgruppe"] for x in ergebnis(context)["starter"]]


@then("hat jedes der beiden Turniere eine eigene Platzierung ab Platz 1")
def s(context):
    for i in (0, 1):
        sende(context, i)
        e = {x["startNr"]: x["ergebnis"] for x in ergebnis(context)["starter"]}
        assert sorted(e) == [12 + i, 14 + i, 16 + i, 18 + i], e
        # Gesamt 1., 3., 5. … wird im eigenen Turnier 1., 2., 3.: ohne die Starter des anderen Turniers
        plaetze = [(e[n]["platzGesamtVon"], e[n]["platzTurnierVon"], e[n]["platzTurnierBis"]) for n in sorted(e)[:3]]
        assert plaetze == [(1 + i, 1, 1), (3 + i, 2, 2), (5 + i, 3, 3)], plaetze


@then("enthält kein Starter der Ergebnisdatei Punkte oder Platzierungen für den Aufstieg")
def s(context):
    for x in ergebnis(context)["starter"]:
        e = x["ergebnis"]
        for feld in ("punkte", "platzierungenGesamt", "punkteGesamt"):
            assert feld in e and e[feld] is None, e
        assert not e["aufstieg"], e


@when("ich Startnummer {nr:d} wegen Schrittbegrenzung verwarne")
@given("ich Startnummer {nr:d} wegen Schrittbegrenzung verwarne")
def s(context, nr):
    context.programm.tu("schrittbegrenzung", turnier=0, nummer=nr)


@when("ich Startnummer {nr:d} wegen Schrittbegrenzung verwarne und die Rückfrage bejahe")
def s(context, nr):
    context.programm.tu("antworten", vorgabe=True)
    context.programm.tu("schrittbegrenzung", turnier=0, nummer=nr)


@when("ich Startnummer {nr:d} wegen Schrittbegrenzung disqualifiziere")
def s(context, nr):
    context.programm.tu("schrittbegrenzung", turnier=0, nummer=nr, disqualifikation=True)


@then("ist für Startnummer {nr:d} eine Verwarnung vermerkt")
def s(context, nr):
    vermerke = turnier(context)["runden"][0]["schrittvermerke"]
    assert {"startnummer": nr, "art": "Verwarnung"} in vermerke, vermerke
    assert not [a for a in turnier(context)["runden"][0].get("ausfaelle", []) if a["startnummer"] == nr]


@given("Startnummer {nr:d} ist in einem anderen Standardturnier der Veranstaltung schon verwarnt")
def s(context, nr):
    verwarnt_anderswo(context, nr, "Standard")


@given("Startnummer {nr:d} ist in einem Lateinturnier der Veranstaltung schon verwarnt")
def s(context, nr):
    verwarnt_anderswo(context, nr, "Latein")


def verwarnt_anderswo(context, nr, art):
    def tue(v):
        t = json.loads(json.dumps(v["turniere"][0]))
        t.update(id=8, turnierart=art, startgruppe="Hgr II", titel="Anderes Turnier", turnierNummer="9002")
        t["runden"] = [dict(t["runden"][0], schrittvermerke=[{"startnummer": nr, "art": "Verwarnung"}])]
        v["turniere"].append(t)
    context.programm.aendere(tue)


@then("hat das Programm auf die zweite Verwarnung hingewiesen")
def s(context):
    assert any("weite" in f and "erwarn" in f for f in context.programm.fragen), context.programm.fragen


@given("das Turnier ist gelaufen, Startnummer {nr:d} wurde in der Vorrunde disqualifiziert")
def s(context, nr):
    f = fahrt(context).beginne()
    f.zur_wertung()
    f.werte_kreuze(6)
    context.programm.tu("schrittbegrenzung", turnier=0, nummer=nr, disqualifikation=True)
    f.naechste_runde(6)
    f.bis_ergebnis()
    schliesse_ab(context, 0)


@then("ist Startnummer {nr:d} in der Ergebnisdatei disqualifiziert")
def s(context, nr):
    x = starter_im_ergebnis(context, nr)
    assert x["ergebnis"]["vd"] == 2, x  # 1 = Verwarnung, 2 = Disqualifikation


@given("„{name}“ hat laut Startbuch in Standard die Klasse {klasse} bekommen")
def s(context, name, klasse):
    context.programm.aendere(lambda v: startbuch(v, name, "Standard").update(startklasse=klasse))


@when("ich das Turnier „{name}“ beginne und die Rückfrage verneine")
def s(context, name):
    context.T = turnierindex(context.programm.stand(), name)
    context.antwort = context.programm.tu("weiter", turnier=context.T)


@then("erscheint die Warnung im vorgegebenen Wortlaut mit „{name}“")
def s(context, name):
    f = " ".join(context.programm.fragen)
    for satz in ("Folgende Paare haben in Ihrem Startbuch eine abweichende Klassenangabe:", name,
                 "Bitte prüfen Sie, ob noch Laufzetteldaten nicht eingetragen wurden oder das \"Sieger\"-Flag vergessen wurde.",
                 "Ist dies beides nicht der Fall, so müssen Sie ggf. den Start einzelner Paare ablehnen."):
        assert satz in f, f


@then("erscheint keine Warnung zum Startbuch")
def s(context):
    assert not [f for f in context.programm.fragen if "Startbuch" in f], context.programm.fragen


@then("das Turnier hat nicht begonnen")
def s(context):
    assert turnier(context)["ablauf"]["zustand"] != "laeuft"


@then("das Turnier hat begonnen")
def s(context):
    assert context.antwort["ok"] and turnier(context)["ablauf"]["zustand"] == "laeuft", context.antwort


def iso(tag):
    return datetime.datetime.strptime(tag, "%d.%m.%Y").date().isoformat()


@given("im Veranstaltungsordner liegt „{titel}“ vom {von} bis zum {bis}")
def s(context, titel, von, bis):
    v = modell.veranstaltung(2)
    v.update(titel=titel, datumVon=iso(von), datumBis=iso(bis))
    context.programm.lade(v)
    context.programm.tu("ablegen", name=titel)
    context.daten["andere"] = titel


@when("ich eine Veranstaltung für den {tag} anlege")
def s(context, tag):
    context.programm.tu("antworten", vorgabe=False)
    context.antwort = context.programm.tu("nachbartage", von=iso(tag), bis=iso(tag))


@then("erscheint {ob} Warnung vor der anderen Veranstaltung")
def s(context, ob):
    hat = any(context.daten["andere"] in w for w in context.antwort["warnung"])
    assert hat == (ob == "eine"), context.antwort


@then("hat die Veranstaltung Turniere an {n:d} Tagen")
def s(context, n):
    v = context.programm.stand()
    assert len({t["datum"] for t in v["turniere"]}) == n
    assert (v["datumVon"], v["datumBis"]) == ("2027-03-13", "2027-03-14")


@given("eine gespeicherte Veranstaltung, die ein Arbeitsplatz im Netz mitliest")
def s(context):
    context.programm.lade(modell.veranstaltung(4))
    context.execute_steps("Wenn ich die Veranstaltung speichere und wieder öffne")
    context.add_cleanup(lambda: context.programm.tu("arbeitsplatz", tun="trennen"))
    assert context.programm.tu("arbeitsplatz")["gleich"]


@when("am Hauptrechner für „{name}“ in Standard {punkte:d} Punkte und eine Verwarnung eingetragen werden")
def s(context, name, punkte):
    context.programm.tu("startbuch", starter=starter(context.programm.stand(), name)["id"], punkte=punkte)


@then("zeigt der Arbeitsplatz für „{name}“ dieselben Startbuchdaten")
def s(context, name):
    a = context.programm.tu("arbeitsplatz")
    b = startbuch(a["veranstaltung"], name, "Standard")
    assert a["gleich"] and b["punkte"] == 77 and b["verwarnungSchritt"], b


# --- 3 Aufstieg, 4 Ausdrucke -----------------------------------------------------------

@given("Startnummer {nr:d} hat laut Startbuch kein Aufstiegsziel")
def s(context, nr):
    context.programm.aendere(lambda v: startbuch(v, "Muster%d" % nr, "Standard").update(zielPunkte=-1, zielPlatzierungen=-1))


@given("Startnummer {nr:d} startet in Latein in einer höheren Klasse")
def s(context, nr):
    context.programm.aendere(lambda v: startbuch(v, "Muster%d" % nr, "Latein").update(startklasse="A"))
    context.buecher = [x["startbuch"] for x in context.programm.stand()["starter"]]


@then("das Startbuch der Starter ist unverändert")
def s(context):
    assert [x["startbuch"] for x in context.programm.stand()["starter"]] == context.buecher


@given("ein Turnier mit {n:d} Paaren, Startnummer {nr:d} fehlt unentschuldigt")
def s(context, n, nr):
    context.programm.lade(modell.veranstaltung(n))
    context.programm.tu("antworten", vorgabe=True)
    fahrt(context).weiter()
    context.programm.tu("alleAnwesend", turnier=0)
    context.programm.tu("anwesenheit", turnier=0, nummer=nr, wert="unentschuldigt")


@then("stehen dort die Startnummern {a:d} bis {b:d} als startend")
def s(context, a, b):
    startend = [z for x in context.blatt["abschnitte"] if "Nicht startend" not in x["ueberschrift"] for z in x["zeilen"]]
    da = [int(z[0]) for z in startend if z[0].isdigit()]
    assert da == list(range(a, b + 1)), da


@then("Startnummer {nr} steht unter „{ueberschrift}“")
def s(context, nr, ueberschrift):
    teil = [a for a in context.blatt["abschnitte"] if ueberschrift in a["ueberschrift"]]
    assert teil and any(nr in z for z in teil[0]["zeilen"]), text(context.blatt)


@then("stehen dort die Startnummern {a} und {b} mit dem Platz „{platz}“")
def s(context, a, b, platz):
    for nr in (a, b):
        assert platz in zeile_mit(context.blatt, nr), zeilen(context.blatt)


@then("steht dort Startnummer {nr} mit dem Platz „{platz}“")
def s(context, nr, platz):
    assert platz in zeile_mit(context.blatt, nr), zeilen(context.blatt)


@then("nennt kein Ausdruck des Turniers eine Prüfsumme")
def s(context):
    geprueft = 0
    for x in context.programm.tu("listen")["listen"]:
        d = context.programm.tu("druck", liste=x["kennung"], turnier=0, runde=0 if x["ebene"] == 2 else -1)
        if not d["druckfehler"]:
            geprueft += 1
            assert "rüfsumme" not in text(d) and "hecksum" not in text(d), x
    assert geprueft > 20, geprueft
    assert context.programm.tu("druck", liste="wdsf-pruefsummen", turnier=0)["druckfehler"]


@then("steht dort ein Hinweis auf die Verwarnung von Startnummer {nr} wegen Schrittbegrenzung")
def s(context, nr):
    hinweise = [h for a in context.blatt["abschnitte"] for h in a["hinweise"]]
    assert any("chrittbegrenzung" in h and nr in h for h in hinweise), hinweise


@then("gibt es für jeden der {n:d} Wertungsrichter einen Zettel")
def s(context, n):
    assert [z["kuerzel"] for z in context.blatt["zettel"]] == [chr(65 + i) for i in range(n)], context.blatt["zettel"]


@then("am oberen Rand stehen Turniernummer {nr}, die Runde und die DTV-ID des Wertungsrichters")
def s(context, nr):
    for i, z in enumerate(context.blatt["zettel"]):
        # Runde 1; bei der Endrunde stünde dort ER
        assert z["kennzeile"] == "%s # 1 # DE1%08d" % (nr, i + 1), z["kennzeile"]


@then("der Zettel nennt die verlangte Zahl der Kreuze")
def s(context):
    n = context.fahrt.runde()["zuQualifizieren"]
    assert n > 0 and all(str(n) in z["vorgabe"] for z in context.blatt["zettel"]), (n, context.blatt["zettel"][0])


@then("nennt weder die Ergebnisliste noch der HTML-Export Aufstiegspunkte")
def s(context):
    assert "Punkte" not in text(drucke(context, "Ergebnisliste"))
    ordner = os.path.join(context.ordner, "html")
    dateien = context.programm.tu("html", ordner=ordner)["dateien"]
    assert dateien
    for name in dateien:
        if name.endswith(".html"):
            with open(os.path.join(ordner, name), encoding="utf-8") as d:
                inhalt = d.read()
            assert "Aufstieg" not in inhalt and "Punkte" not in inhalt, name


# --- 5 Nachmeldung und Adresse -----------------------------------------------------------

def melde_nach(context, turnier, paar):
    context.antwort = context.programm.tu("nachmelden", turnier=turnierindex(context.programm.stand(), turnier), paar=paar)


@when("ich das Paar „{name}“ mit seinen DTV-Nummern zu „{turnier}“ nachmelde")
def s(context, name, turnier):
    melde_nach(context, turnier, {"vorname": "Nils", "nachname": name, "dtvId": "DE200000005",
                                  "vorname2": "Ida", "nachname2": "Irgendwo", "dtvId2": "DE200000006"})


@when("ich ein Paar ohne DTV-Nummern zu „{turnier}“ nachmelde")
def s(context, turnier):
    melde_nach(context, turnier, {"vorname": "Neu", "nachname": "Neumann", "vorname2": "Nina", "nachname2": "Neufrau"})


@then("ist „{name}“ im Turnier „{turnier}“ nachgemeldet")
def s(context, name, turnier):
    assert context.antwort["ok"], context.antwort
    assert meldung(context.programm.stand(), turnier, name)["status"] == "nachgemeldet"


@then("sein Startbuch kommt aus der Starterliste der ESV")
def s(context):
    x = next(x for x in context.programm.stand()["starter"] if x["id"] == context.antwort["starter"])
    assert context.antwort["abgleich"] and x["paarId"] == "70003" and x["startbuch"][0]["startklasse"] == "C", (context.antwort, x)


@then("meldet der Abgleich, dass die ESV dieses Paar nicht führt")
def s(context):
    assert context.antwort["abgleich"] and "führt dieses Paar nicht" in context.antwort["meldung"], context.antwort


@then("lehnt das Programm die Nachmeldung ab")
def s(context):
    assert not context.antwort["ok"] and "erlaubt zu diesem Turnier keine Nachmeldungen" in context.antwort["grund"], context.antwort


@given("eine zweite ESV unter einer anderen Adresse")
def s(context):
    context.zweite = Attrappe("esv_testserver", context.ordner, ESV)
    context.add_cleanup(context.zweite.beende)


@when("ich die Adresse der zweiten ESV eintrage und den Zugang prüfe")
def s(context):
    context.antwort = zugang(context, context.zweite)


@then("ist nur die zweite ESV gefragt worden")
def s(context):
    assert context.antwort["adresse"] == context.zweite.basis, context.antwort
    assert context.zweite.stand()["anfragen"] and not esv(context).stand()["anfragen"]


@when("ich die Adresse „{adresse}“ eintrage und den Zugang prüfe")
def s(context, adresse):
    context.antwort = zugang(context, None, adresse)


@then("nimmt das Programm die Adresse nicht an")
def s(context):
    assert not context.antwort.get("gespeichert") and "https" in json.dumps(context.antwort), context.antwort


# --- Formation und JMC ----------------------------------------------------------------------

FORMATION = "Formation Hauptgruppe Oberliga Latein"


@then("hat das Team „{team}“ {n:d} gemeldete Aktive")
def s(context, team, n):
    assert len(starter(context.programm.stand(), team)["aufstellung"]["aktive"]) == n


@then("für die erste Runde sind die {n:d} mit Startaufstellung vorgemerkt")
def s(context, n):
    a = starter(context.programm.stand(), "TSC Erfunden A")["aufstellung"]["aktive"]
    assert [x["startet"] for x in a] == [True] * n + [False], a


@given("ein laufendes Formationsturnier der ESV mit {n:d} Teams")
def s(context, n):
    esvdaten.aendere_startliste(context, esvdaten.melde_teams(n, 9003))
    lege_an(context)
    context.T = turnierindex(context.programm.stand(), FORMATION)
    context.fahrt = fahrt(context, context.T).beginne()


@given("ein gelaufenes Formationsturnier der ESV mit {n:d} Teams")
def s(context, n):
    context.execute_steps("Angenommen ein laufendes Formationsturnier der ESV mit %d Teams" % n)
    context.fahrt.mit_finalen()
    schliesse_ab(context, context.T)


@given("ein gelaufenes JMC-Formationsturnier der ESV mit {n:d} Teams")
def s(context, n):
    esvdaten.aendere_startliste(context, esvdaten.melde_teams(n, 9004, vorlage=80002))
    lege_an(context)
    context.T = next(i for i, t in enumerate(context.programm.stand()["turniere"]) if t["wettbewerbsart"] == "FormationJMC")
    context.fahrt = fahrt(context, context.T).beginne().mit_finalen()
    schliesse_ab(context, context.T)


@then("nimmt die Prüfung vor dem Senden die Ergebnisdatei ohne Fehler an")
def s(context):
    ergebnis(context)
    assert not context.antwort["blockierend"], context.antwort["blockierend"]


@then("die Ergebnisdatei nennt den Tanz „{tanz}“ und die Runden „{runden}“")
def s(context, tanz, runden):
    e = ergebnis(context)
    assert e["taenze"] == [tanz], e["taenze"]
    assert ", ".join("%s %s" % (r["runde"], r["typ"]) for r in e["ablauf"]) == runden, e["ablauf"]


@then("die Ergebnisdatei nennt eine Stichrunde um Platz {platz:d} mit {n:d} Teams und ihren Wertungen")
def s(context, platz, n):
    e = ergebnis(context)
    assert [(r["runde"], r["typ"], r["platz"]) for r in e["stichrunden"]] == [("PSR", "FP", platz)], e["stichrunden"]
    dabei = [s for s in e["starter"] if s["stichrundenwertung"]]
    assert len(dabei) == n and len(e["stichrundentabellen"][0][0]) == n, dabei
    # Platz der Stichrunde (vorletzte Zahl) und Platz im Turnier passen zusammen.
    for s in dabei:
        assert s["stichrundenwertung"]["wertung"][0][-2] + platz - 1 == (s["ergebnis"]["platzGesamtVon"] + s["ergebnis"]["platzGesamtBis"]) / 2, s


@given("ein Aufstiegsturnier für Formationen der ESV mit {n:d} Teams, drei davon gleichauf an der Spitze")
def s(context, n):
    # Ligaturniere kennen keine Stichrunde (TSO G I 15), Aufstiegsturniere schon.
    esvdaten.aendere_turniere(context, lambda o: [t.update(turnierform="AT") for t in o["turniere"] if t["id"] == 9003])
    context.execute_steps("Angenommen ein laufendes Formationsturnier der ESV mit %d Teams" % n)

    def gleichauf(t, r):
        # Jedes der drei Teams bekommt in jeder Gruppe von Wertungsrichtern einmal Platz 1, 2 und 3.
        modell.plaetze(t, r)
        gruppen = [g["wertungsrichter"] for g in r["wrGruppen"]]
        alle = r.get("wertungsrichter") or t["wertungsrichter"]
        for zeile, nr in enumerate(r["startnummern"]):
            if nr < 15:
                r["wertungen"][0][zeile] = [(nr - 12 + next(g.index(w) for g in gruppen if w in g)) % 3 + 1 for w in alle]
    context.fahrt.mit_finalen(gleichauf)
    schliesse_ab(context, context.T)


@then("nennt die Ergebnisdatei für Startnummer {nr:d} genau die eingesetzten Aktiven")
def s(context, nr):
    eingesetzt = context.programm.tu("eingesetzt", turnier=context.T, nummer=nr)["aktive"]
    ids = [p["id"] for p in starter_im_ergebnis(context, nr)["personen"]]
    # Vier Aktive sind gemeldet, der letzte war nie aufgestellt.
    assert len(eingesetzt) == 3 and ids == ["DE300000000", "DE300000001", "DE300000002"], (eingesetzt, ids)


@given("das Endergebnis ist gesendet")
def s(context):
    sende(context, fassung="2.0.0")
    assert ergebnis(context)["endergebnis"]


@then("verlangt das Programm {ob} neuen Upload")
def s(context, ob):
    assert context.programm.tu("esvSperre", turnier=context.T)["erneut"] == (ob == "einen")


@when("eine Stichrunde um Platz 1 gewertet wird")
def s(context):
    context.programm.tu("antworten", vorgabe=True)
    a = context.programm.tu("stichrunde", turnier=context.T)

    def tue(v):
        assert v["turniere"][context.T]["stichrunden"], (a, context.programm.tu("ergebnis", turnier=context.T))
        r = v["turniere"][context.T]["stichrunden"][0]
        assert sorted(r["startnummern"]) == [12, 13, 14], r
        n = len(v["turniere"][context.T]["wertungsrichter"])
        r["wertungen"] = [[[nr - 11] * n for nr in r["startnummern"]]]
        r["erfassteZettel"] = v["turniere"][context.T]["wertungsrichter"]
    context.programm.aendere(tue)


@then("nennt die Ergebnisdatei je Runde die ausgeloste Startreihenfolge")
@then("die Ergebnisdatei nennt je Runde die ausgeloste Startreihenfolge")
def s(context):
    ausgelost = [[nr for gruppe in r["auslosung"]["gruppen"][0] for nr in gruppe] for r in turnier(context)["runden"]]
    uebertragen = [r["startreihenfolge"] for r in ergebnis(context)["ablauf"]]
    assert len(ausgelost) > 1 and uebertragen == ausgelost, (uebertragen, ausgelost)
    assert ausgelost[0] != sorted(ausgelost[0]), "die Auslosung ist zufällig nach Startnummern geordnet"


@given("eine Formationsrunde mit Punkten je Wertungsgebiet ist auf den Geräten freigegeben")
def s(context):
    context.programm.lade(modell.veranstaltung(6, richter=6, wettbewerbsart="Formation", turnierform="LT", startklasse="Oberliga",
                                               startgruppe="Hauptgruppe", turnierart="Latein", taenze=["Vortrag"]))
    fahrt(context).beginne().zur_wertung()
    context.programm.tu("server")
    context.freigabe = context.programm.tu("freigeben", turnier=0, runde=0)["freigabe"]
    context.netz = netzgeraet(context, "A")
    context.netzrunde = context.netz.runde()


def gib_ab(context, kreuze):
    """Punkte 9, 8, 7 … in beiden Gebieten: Die ersten Formationen haben die höchsten Summen."""
    r = context.netzrunde
    n = len(r["taenze"][0]["gruppen"][0]) if len(r["taenze"][0]["gruppen"]) == 1 else 6
    context.revision = getattr(context, "revision", 0) + 1
    context.antwort = context.netz.hole("POST", "runde/%s/absenden" % context.freigabe, {
        "revision": context.revision, "werte": [kreuze], "gebiete": [g["kuerzel"] for g in r["gebiete"]],
        "punkte": [[9 - i for i in range(n)]] * 2, "bestaetigt": False})


@when("Wertungsrichter A Kreuze abgibt, die nicht zu seinen Punkten passen")
def s(context):
    gib_ab(context, [0, 0, 1, 1, 1, 1])


@when("Wertungsrichter A mehr Kreuze abgibt als vorgegeben")
def s(context):
    gib_ab(context, [1, 1, 1, 1, 1, 0])


@when("Wertungsrichter A Kreuze passend zu Punkten und Vorgabe abgibt")
def s(context):
    gib_ab(context, [1, 1, 1, 1, 0, 0])


@then("weist der Turnierrechner auf den Widerspruch zu den Punkten hin")
def s(context):
    assert context.antwort[0] == 409 and context.antwort[1]["text"] == "Die Wertung passt nicht zu den Punkten.", context.antwort


@then("weist der Turnierrechner auf die Kreuzvorgabe hin")
def s(context):
    assert context.antwort[0] == 409 and context.antwort[1]["warnungen"] == ["Vortrag: 5 statt 4 Kreuze."], context.antwort


@then("nimmt der Turnierrechner die Wertung an")
def s(context):
    assert context.antwort[0] == 200, context.antwort


@given("das Team „{team}“ darf {a:d} bis {b:d} Aktive je Geschlecht und keinen Ausländer aufstellen")
def s(context, team, a, b):
    context.T = turnierindex(context.programm.stand(), FORMATION)
    context.programm.aendere(lambda v: starter(v, team)["aufstellung"].update(min=a, max=b, ausland=0))


@given("„{name}“ hat die Staatsangehörigkeit {nation}")
def s(context, name, nation):
    def tue(v):
        for a in starter(v, "TSC Erfunden A")["aufstellung"]["aktive"]:
            if a["person"]["nachname"] == name:
                a["nationalitaet"] = nation
    context.programm.aendere(tue)


@when("ich für die {r:d}. Runde nur „{a}“ und „{b}“ aufstelle")
def s(context, r, a, b):
    context.antwort = context.programm.tu("aufstellung", turnier=context.T, runde=r - 1, aktive=[a, b])


@when("ich für die {r:d}. Runde nur „{a}“ aufstelle")
def s(context, r, a):
    context.antwort = context.programm.tu("aufstellung", turnier=context.T, runde=r - 1, aktive=[a])


@then("meldet das Programm keine Abweichung")
def s(context):
    assert "erlangt" not in context.antwort["befund"] and "usländ" not in context.antwort["befund"], context.antwort


@then("meldet das Programm zu wenige Aktive")
def s(context):
    assert "mindestens" in context.antwort["befund"], context.antwort


@then("meldet das Programm zu viele Ausländer")
def s(context):
    assert "usländ" in context.antwort["befund"] or "Staats" in context.antwort["befund"], context.antwort


@then("zeigt die Aufstellung von „{team}“ die Aktiven als „Nachname, Vorname / Nation (Geschlecht)“ nach dem Namen sortiert")
def s(context, team):
    context.T = turnierindex(context.programm.stand(), FORMATION)
    a = context.programm.tu("aufstellung", turnier=context.T, runde=0)["aktive"]
    assert [x.split("   ")[0] for x in a] == ["Nachname%d, Vorname%d / GER (%s)" % (i, i, "mw"[i % 2]) for i in range(4)], a

"""Was die Schritte gemeinsam brauchen: Nachbauten und Geräte je Szenario, Ausdrucke als Daten."""
import json
import os

from unterbau import Attrappe, Geraet, Netzgeraet

ESV = ("pruef", "geheim", "TOKEN-1")
WDSF_TOKEN = "WDSF-TOKEN"
LISTEN = {"Korrigierte Startliste": "startliste-korrigiert", "Startliste": "startliste", "Ergebnisliste": "ergebnisliste",
          "Ausgeschiedene Paare": "ausgeschiedene", "Qualifizierte Paare": "qualifizierte", "Wertungsrichterzettel": "wr-zettel",
          "Wertungen der Runde": "wertungen", "Rundenauslosung nach Gruppen": "auslosung-gruppen",
          "Rundenauslosung nach Paaren": "auslosung-paare", "Offizielle des Turniers": "offizielle-turnier",
          "Wertungstabelle gesamt": "wertungstabelle-gesamt", "Wertungstabelle Endrunde": "wertungstabelle",
          "Qualifikationsübersicht": "qualifikation", "WDSF-Prüfsummen": "wdsf-pruefsummen", "Turnierbericht": "turnierbericht",
          "Einzelwertungen AJS": "ajs-einzelwertungen", "Ergebnis AJS": "ajs-ergebnis",
          "Wertungsabweichungen AJS": "ajs-abweichungen", "Wertungsabweichungen Endrunde": "platzabweichungen",
          "Abgleich der digitalen Wertung": "digi-abgleich", "Deckblatt": "deckblatt",
          "Startliste mit Ergebnis": "startliste-ergebnis", "Wertungstabelle Skating": "wertungstabelle-skating",
          "Ausgefüllte Wertungsrichterzettel": "wr-zettel-ausgefuellt"}


def turnier(context):
    return context.programm.stand()["turniere"][context.T]


def drucke(context, name, runde=-1, **mehr):
    a = context.programm.tu("druck", liste=LISTEN[name], turnier=context.T, runde=runde, **mehr)
    assert not a["druckfehler"], a["druckfehler"]
    context.blatt = a
    return a


def zeilen(blatt):
    return [z for a in blatt["abschnitte"] for z in a["zeilen"]]


def text(blatt):
    return json.dumps(blatt, ensure_ascii=False)


def zeile_mit(blatt, nummer):
    """Die Tabellenzeile zu einer Startnummer (erste Spalten: Platz und Nummer)."""
    treffer = [z for z in zeilen(blatt) if str(nummer) in z[:3]]
    assert treffer, "Startnummer %s steht nicht im Ausdruck: %s" % (nummer, zeilen(blatt))
    return treffer[0]


def esv(context):
    """Die nachgebaute ESV, je Szenario mit den erfundenen Daten ab Werk."""
    if context.esv is None:
        context._root["esv"] = context.esv = Attrappe("esv_testserver", context.ordner, ESV)
    return context.esv


def wdsf(context):
    if context.wdsf is None:
        context._root["wdsf"] = context.wdsf = Attrappe("wdsf_testserver", context.ordner, (WDSF_TOKEN,))
    return context.wdsf


def geraet(context, richter):
    """Das Gerät eines Wertungsrichters im Browser, beim ersten Mal wird er dort angemeldet."""
    if richter not in context.geraete:
        if context.browser is None:
            from playwright.sync_api import sync_playwright
            context._root["playwright"] = sync_playwright().start()
            pfad = os.environ.get("TZ_CHROMIUM") or ("/opt/pw-browsers/chromium" if os.path.exists("/opt/pw-browsers/chromium") else None)
            context._root["browser"] = context._root["playwright"].chromium.launch(executable_path=pfad)
        g = context.geraete[richter] = Geraet(context.browser, context.programm.tu("server")["port"])
        g.anmelden(pin(context, richter))
    return context.geraete[richter]


def netzgeraet(context, richter, name="netzgeraet"):
    g = Netzgeraet(context.programm.tu("server")["port"], name)
    g.anmelden(pin(context, richter))
    return g


def pin(context, richter):
    liste = context.programm.tu("pins", turnier=context.T, frei=True)["pins"]
    return next(p["pin"] for p in liste if p["kennung"] == richter)

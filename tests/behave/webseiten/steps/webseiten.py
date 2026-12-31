"""Schritte der Browserseiten. Turniere werden nach ihrer Art gesucht, nicht nach festen Nummern."""
import json
import os
import re
import sys
import urllib.request

from behave import given, then, when

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from environment import Server  # noqa: E402

GROESSEN = {"Monitor": (1920, 1080), "Monitor hochkant": (1080, 1920), "Tablet": (1180, 820), "Handy": (390, 844)}
OHNE_PROXY = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def turnier(context, art):
    alle = context.veranstaltung["turniere"]
    fertig = [t for t in alle if t["runden"] and t["runden"][-1]["art"] == "endrunde" and t["ablauf"]["ende"]]
    if art == "absolut":
        return next(t for t in fertig if t["runden"][-1].get("verfahren") == "ajs")
    fuehrend = next(t for t in fertig if t.get("kombination"))
    if art == "führend":
        return fuehrend
    return next(t for t in alle if t["id"] == fuehrend["kombination"]["mit"][0])


def server(context):
    if context.server is None:
        context.server = Server(context.ordner, context.veranstaltung)
    return context.server


def hole(context, pfad):
    with OHNE_PROXY.open(server(context).basis + pfad, timeout=10) as a:
        return json.load(a)


def oeffne(context, pfad, groesse):
    if context.kontext is not None:
        context.kontext.close()
    breite, hoehe = GROESSEN[groesse]
    context.kontext = context.browser.new_context(viewport={"width": breite, "height": hoehe}, locale="de-DE")
    context.seite = context.kontext.new_page()
    context.seite.goto(server(context).basis + pfad)


def tabelle(context):
    """Zeilen der gezeigten Ergebnistabelle als (Platz, Startnummer)."""
    context.seite.wait_for_selector("td.platz")
    return [tuple(z.locator("td").nth(i).inner_text() for i in (0, 1))
            for z in context.seite.locator("tr:has(td.platz)").all()]


@given("im kombinierten Turnier läuft noch die Siegerehrung")
def _(context):
    turnier(context, "führend")["ablauf"].update(zustand="laeuft", schritt="endrundenergebnis")


@given("im Turnier mit absoluter Wertung ist ein Paar der Endrunde ab dem zweiten Tanz disqualifiziert")
def _(context):
    runde = turnier(context, "absolut")["runden"][-1]
    context.nummer = runde["startnummern"][0]
    runde["ausfaelle"] = [{"startnummer": context.nummer, "abTanz": 1, "art": "disqualifikation",
                           "entschuldigt": False, "begruendung": "Geheimer Grund"}]


@when("ich am {groesse} nur das {art} Turnier öffne")
def _(context, groesse, art):
    context.art = art.replace("führende", "führend").replace("absolut gewertete", "absolut")
    oeffne(context, "/monitor?sprache=de&turnier=%d" % turnier(context, context.art)["id"], groesse)
    context.seite.wait_for_selector("table")


@then("stehen dort dieselben Plätze wie in der Rotation")
def _(context):
    t = turnier(context, context.art)
    rotation = {}
    for b in hole(context, "/api/monitor?turniere=%d&listen=ergebnis" % turnier(context, "führend")["id"])["bildschirme"]:
        if b["turnier"] == context.seite.locator("h1").inner_text():
            rotation.update({str(z["startnummer"]): z["platz"] for z in b["zeilen"]})
    assert rotation, "Die Rotation zeigt „%s“ nicht" % t["titel"]
    zeilen = tabelle(context)
    assert zeilen[0][0] == "1.", zeilen
    assert all(rotation.get(nr) == platz for platz, nr in zeilen), (zeilen, rotation)


@then("steht dort die Startliste und kein Platz")
def _(context):
    assert context.seite.locator(".art").inner_text() == "Startliste"
    assert context.seite.locator("td.platz").count() == 0
    assert context.seite.locator("td").count() > 0, "Startliste ist leer"


@then("liefert der Server für beide Turniere kein Ergebnis")
def _(context):
    for art in ("führend", "Partner"):
        nr = turnier(context, art)["id"]
        assert hole(context, "/api/turnier/%d/ergebnis" % nr)["starter"] == []
        assert not [b for b in hole(context, "/api/monitor?turniere=%d&listen=ergebnis" % nr)["bildschirme"]]


@then("ist die ganze Tabelle zu sehen")
def _(context):
    b, h = context.seite.viewport_size["width"], context.seite.viewport_size["height"]
    # In einem Zug messen: Sobald die Verbindung steht, baut die Seite die Tabelle neu auf.
    r = context.seite.evaluate("() => { const r = document.querySelector('table').getBoundingClientRect();"
                               " return {x: r.x, y: r.y, width: r.width, height: r.height}; }")
    assert r["x"] >= 0 and r["x"] + r["width"] <= b and r["y"] + r["height"] <= h, (r, b, h)


@then("ist in der Rotation am {groesse} jede Zeile jedes Ergebnisses zu sehen")
def _(context, groesse):
    folge = hole(context, "/api/monitor?listen=ergebnis,zeitplan&zeilen=12")
    assert max(len(b.get("zeilen", [])) for b in folge["bildschirme"]) >= 12, "keine lange Liste zum Prüfen"
    for i in range(len(folge["bildschirme"])):
        oeffne(context, "/api/info", groesse)  # nur für die Herkunft; die Seite folgt nach dem Umlenken
        nur_dieser = {**folge, "bildschirme": [folge["bildschirme"][i]]}
        context.seite.route("**/api/monitor*", lambda r, _, antwort=nur_dieser: r.fulfill(json=antwort))
        context.seite.goto(server(context).basis + "/monitor")
        context.seite.wait_for_selector(".inhalt table")
        ueber = context.seite.evaluate("() => { const i = document.querySelector('.inhalt'); return i.scrollHeight - i.clientHeight; }")
        assert ueber <= 1, "Bildschirm %d: %d px abgeschnitten" % (i, ueber)


@then("sind die Namen in der Rotation am Monitor mindestens {anteil:d} Tausendstel der Bildhöhe groß")
def _(context, anteil):
    folge = hole(context, "/api/monitor?listen=ergebnis,ausgeschiedene,startliste")
    assert max(len(b["zeilen"]) for b in folge["bildschirme"]) >= 8, "keine volle Liste zum Messen"
    for i, b in enumerate(folge["bildschirme"]):
        oeffne(context, "/api/info", "Monitor")
        context.seite.route("**/api/monitor*", lambda r, _, antwort={**folge, "bildschirme": [b]}: r.fulfill(json=antwort))
        context.seite.goto(server(context).basis + "/monitor")
        context.seite.wait_for_selector("table.liste")
        px = context.seite.evaluate("() => parseFloat(getComputedStyle(document.querySelector('table.liste')).fontSize)")
        assert px * 1000 >= anteil * GROESSEN["Monitor"][1], "Bildschirm %d: %.1f px" % (i, px)


@when("ich die Rotation mit dem Ergebnis des {verband}-Turniers ohne Angabe einer Sprache öffne")
def _(context, verband):
    t = turnier(context, "absolut" if verband == "WDSF" else "führend")
    assert (t.get("zulassung") == "WDSF") == (verband == "WDSF"), t.get("zulassung")
    oeffne(context, "/monitor?listen=ergebnis&turniere=%d" % t["id"], "Monitor")
    context.seite.wait_for_selector("td.platz")


@then("sind Überschrift, Zahl der Starter und Spaltenköpfe englisch")
def _(context):
    texte = [context.seite.locator(x).first.inner_text() for x in (".art", ".untertitel", "th >> nth=0", "th >> nth=2")]
    assert texte[0] == "Final result" and re.fullmatch(r"\d+ (couples|entrants|starters)", texte[1]) and texte[2:] == ["Place", "Entrants"], texte


@then("steht das disqualifizierte Paar mit D ohne Punkte am Ende")
def _(context):
    platz, nr = tabelle(context)[-1]
    assert nr == str(context.nummer) and platz.endswith("D"), (platz, nr)
    assert context.seite.locator("td.summe").last.inner_text() == "–"
    roh = json.dumps(hole(context, "/api/turnier/%d/ergebnis" % turnier(context, "absolut")["id"]), ensure_ascii=False)
    assert "Geheimer Grund" not in roh


@when("ich das {geraet} der Turnierleitung mit dem Code „{code}“ kopple")
def _(context, geraet, code):
    oeffne(context, "/tablet?sprache=de", geraet)
    if getattr(context, "ersatz", None):
        reiter, daten = context.ersatz
        context.seite.route(re.compile(r"/api/leitung/turnier/\d+/" + reiter), lambda r: r.fulfill(json=daten))
    context.seite.fill(".codefeld", code)
    context.seite.click(".haupt")


@then("bleibt das Tablet ohne Turniere")
def _(context):
    context.seite.wait_for_timeout(500)
    assert context.seite.locator(".codefeld").count() == 1 and context.seite.locator(".turnierkachel").count() == 0


@when("ich die Kachel des Partnerturniers und dann „{reiter}“ antippe")
def _(context, reiter):
    kachel = context.seite.locator(".turnierkachel", has_text="abgeschlossen").filter(has_text="getanzt mit").nth(1)
    kachel.click()
    context.seite.locator(".reiterknopf", has_text=re.compile("^" + reiter)).click()
    context.seite.wait_for_selector("td.platz")


@then("zeigt das Tablet je Turnier ein Ergebnis und das gemeinsame")
def _(context):
    ueberschriften = context.seite.locator("h2, h3").all_inner_texts()
    assert "Gemeinsames Ergebnis" in ueberschriften, ueberschriften
    assert context.seite.locator("table").count() == 3
    for t in context.seite.locator("table").all():
        assert t.locator("td").first.inner_text() == "1."


@then("passt die Seite in der Breite")
def _(context):
    ueber = context.seite.evaluate("() => document.documentElement.scrollWidth - innerWidth")
    assert ueber <= 1, "%d px zu breit" % ueber
    hoehen = {round(p.evaluate("p => { const r = document.createRange(); r.selectNodeContents(p); return r.getClientRects().length; }"))
              for p in context.seite.locator("td.platz").all()}
    assert hoehen == {1}, "Platz bricht um"


def anwesende(context):
    return int(re.search(r"(\d+) anwesend", context.seite.locator("p.hinweis", has_text="gemeldet").inner_text()).group(1))


def starterzeile(context):
    return context.seite.locator("tr", has=context.seite.locator("td.zahl", has_text=re.compile("^%s$" % context.nummer)))


@when("ich ein noch nicht begonnenes Turnier mit offener Anwesenheit öffne")
def _(context):
    # Kleine Abfrage statt fester Nummer: ein Turnier ohne Runden, in dem jemand offen ist.
    t = next(t for t in context.veranstaltung["turniere"] if not t["runden"] and not t["ablauf"]["zustand"]
             and any(m.get("anwesenheit", "offen") == "offen" and m.get("status") != "abgemeldet" for m in t["meldungen"]))
    context.seite.wait_for_selector(".turnierkachel")
    context.seite.evaluate("t => { location.hash = '#a=turnier&r=starter&t=' + t; location.reload(); }", t["id"])
    context.seite.wait_for_selector(".anwknopf")
    context.vorher = anwesende(context)


@when("ich beim ersten offenen Starter „anwesend“ antippe")
def _(context):
    zeile = context.seite.locator("tr", has=context.seite.locator(".anwknopf.schmal")).first
    context.nummer = zeile.locator("td.zahl").first.inner_text()
    zeile.locator(".anwknopf", has_text="anwesend").click()


@then("ist er anwesend und einer mehr zählt als anwesend")
def _(context):
    starterzeile(context).locator(".anwknopf.gesetzt.anwesend").wait_for(timeout=5000)
    assert anwesende(context) == context.vorher + 1


@then("passt die Startliste in der Breite")
def _(context):
    ueber = context.seite.evaluate("() => document.documentElement.scrollWidth - innerWidth")
    assert ueber <= 1, "%d px zu breit" % ueber
    # In einem Zug messen, die Liste kann sich dazwischen neu zeichnen.
    masse = context.seite.evaluate("""() => [...document.querySelectorAll(".anwknopf")]
        .map((k) => k.getBoundingClientRect()).map((k) => Math.min(k.width, k.height))""")
    assert masse and min(masse) >= 44, "Knopf kleiner als 44 px: %s" % masse


@when("ich seinen Vermerk antippe und „offen“ wähle")
def _(context):
    context.seite.wait_for_timeout(1000)  # Sperre gegen Doppeltippen abwarten
    starterzeile(context).locator(".anwknopf.gesetzt").click()
    offen = starterzeile(context).locator(".anwknopf", has_text=re.compile("^offen$"))
    offen.wait_for(timeout=5000)
    context.seite.wait_for_timeout(1000)
    offen.click()


@then("ist er wieder offen und die Zahl der Anwesenden wie zuvor")
def _(context):
    starterzeile(context).locator(".anwknopf.schmal").wait_for(timeout=5000)
    assert anwesende(context) == context.vorher


@when("ich ein laufendes Turnier öffne")
def _(context):
    context.seite.locator(".turnierkachel", has_text="läuft").first.click()
    context.seite.locator(".reiterknopf", has_text=re.compile("^Starter")).click()
    context.seite.wait_for_selector("td.anw")


@then("zeigt der Reiter Starter keine Knöpfe zum Setzen und nennt den Grund")
def _(context):
    assert context.seite.locator(".anwknopf").count() == 0
    assert context.seite.locator("p.hinweis", has_text="erste Runde").count() == 1


NUMMERN = [{"startnummer": n, "name": "Probe %d" % n, "verein": "Verein %d" % n, "kreuze": k} for n, k in ((11, 5), (12, 4), (13, 1))]


@given("der Reiter „zwischenstand“ bekommt eine zweite Runde der Übrigen")
def _(context):
    context.ersatz = ("zwischenstand", {
        "runde": 0, "rundenname": "Vorrunde", "naechste": "Großes Finale", "ziel": "das Große Finale", "qualifiziert": NUMMERN[:2],
        "zweiteRunden": [{"rundenname": "Kleines Finale", "ziel": "das Kleine Finale", "zeilen": NUMMERN[2:]}], "ausgeschieden": []})


@given("der Reiter „ergebnis“ bekommt eine offene Stichrunde")
def _(context):
    context.ersatz = ("ergebnis", {
        "abgeschlossen": False, "warnung": "Erst die Stichrunde auswerten.",
        "stichrunden": [{"rundenname": "Stichrunde um Platz 1", "taenze": ["Langsamer Walzer", "Tango"], "zeilen": NUMMERN[:2]}],
        "zeilen": [dict(z, platz="1.–2.", geteilt=True) for z in NUMMERN[:2]]})


@when("ich von einem abgeschlossenen Turnier den Reiter „{reiter}“ öffne")
def _(context, reiter):
    t = next(t for t in context.veranstaltung["turniere"] if len(t["runden"]) > 1 and t["ablauf"]["ende"] and not t.get("kombination"))
    context.seite.wait_for_selector(".turnierkachel")
    context.seite.evaluate("([t, r]) => { location.hash = '#a=turnier&r=' + r + '&t=' + t; location.reload(); }", [t["id"], reiter])
    context.seite.wait_for_selector(".vorstellungszeile, table")


@then("steht als Überschrift „{text}“")
def _(context, text):
    ueberschriften = context.seite.locator("h2").all_inner_texts()
    assert text in ueberschriften, ueberschriften


@then("steht keine Überschrift mit „{text}“")
def _(context, text):
    assert context.seite.locator("h2", has_text=text).count() == 0


@then("steht als Warnung „{text}“")
def _(context, text):
    assert text in context.seite.locator("p.fehlerhinweis").all_inner_texts()


@when("ich dort die erste Runde wähle und den ersten Starter abhake")
def _(context):
    context.runden = context.seite.locator(".rundenwahl .knopf")
    assert context.runden.count() > 1, "keine Wahl der Runde"
    context.runden.first.click()
    context.seite.wait_for_timeout(500)
    context.seite.locator(".vorstellungszeile").first.click()


@then("ist in der ersten Runde ein Starter abgehakt und in der letzten keiner")
def _(context):
    erledigt = context.seite.locator(".vorstellungszeile.erledigt")
    assert erledigt.count() == 1
    context.runden.last.click()
    context.seite.wait_for_timeout(500)
    assert erledigt.count() == 0
    context.runden.first.click()
    context.seite.wait_for_timeout(500)
    assert erledigt.count() == 1

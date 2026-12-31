"""Die Wertungsseite /digi im Browser gegen den digi_testserver."""
import os
import queue
import re
import socket
import subprocess
import sys
import threading

from behave import given, then, when

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from environment import umgebung  # noqa: E402
from pruefstand import programm  # noqa: E402

GERAETE = {"Tablet quer": (1280, 800), "Tablet hochkant": (800, 1280), "Handy": (390, 844), "Handy quer": (844, 390)}


class DigiServer:
    def __init__(self, fassung):
        endrunde = fassung == "endrunde"  # nur die Endrunde ist frei
        pfad = os.environ.get("DIGI_TESTSERVER") or os.path.join(os.path.dirname(programm()), "..", "server", "digi_testserver")
        for _ in range(5):  # parallele Läufe können sich den Port wegnehmen
            with socket.socket() as s:
                s.bind(("127.0.0.1", 0))
                self.port = s.getsockname()[1]
            self.lauf = subprocess.Popen([pfad, str(self.port), "zu" if endrunde else fassung], env=umgebung(), text=True, stdin=subprocess.PIPE,
                                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            self.zeilen = queue.Queue()
            threading.Thread(target=self._lies, args=(self.lauf.stdout, self.zeilen), daemon=True).start()
            self.pin = {}
            while (zeile := self.zeilen.get(timeout=30)) is not None:
                if treffer := re.match(r"(\w) PIN (\d+)", zeile):
                    self.pin[treffer[1]] = treffer[2]
                if zeile.startswith("App-Port"):
                    self.befehl("browser an")
                    if endrunde:
                        self.befehl("frei 1")
                    return
        raise RuntimeError("digi_testserver startet nicht")

    def befehl(self, text):
        self.lauf.stdin.write(text + "\n")
        self.lauf.stdin.flush()
        while self.zeilen.get(timeout=10) != "ok":
            pass

    @staticmethod
    def _lies(strom, zeilen):
        for zeile in strom:
            zeilen.put(zeile.rstrip())
        zeilen.put(None)

    def beende(self):
        self.lauf.terminate()
        self.lauf.wait(10)


def tasten(context):
    context.seite.wait_for_selector(".saeule .taste")
    return context.seite.evaluate("""() => [...document.querySelectorAll('.saeule .taste')].map(k => {
        const r = k.getBoundingClientRect(); return {text: k.innerText, oben: r.top, hoehe: r.height, breite: r.width}; })""")


@given("der Testserver der digitalen Wertung mit „{fassung}“")
def _(context, fassung):
    context.server = DigiServer(fassung)


@when("der Wertungsrichter auf dem {geraet} wertet")
def _(context, geraet):
    breite, hoehe = GERAETE[geraet]
    context.kontext = context.browser.new_context(viewport={"width": breite, "height": hoehe}, has_touch=True, locale="de-DE")
    context.seite = context.kontext.new_page()
    context.seite.goto("http://localhost:%d/digi" % context.server.port)
    for ziffer in context.server.pin["A"]:
        context.seite.get_by_role("button", name=ziffer, exact=True).click()
    context.seite.wait_for_selector(".saeule, .start")
    if context.seite.locator(".start").count():
        context.seite.locator("#fuss .haupt").click()


@then("ist jede Zahlentaste mindestens {hoehe:d} px hoch und {breite:d} px breit")
def _(context, hoehe, breite):
    alle = tasten(context)
    klein = [t for t in alle if t["hoehe"] < hoehe or t["breite"] < breite]
    assert not klein, "zu klein: %s" % klein


@then("passt die Wertungsseite in der Breite")
def _(context):
    assert context.seite.evaluate("document.documentElement.scrollWidth <= innerWidth")


@when("die Verbindung zum Turnierrechner abreißt")
def _(context):
    context.kontext.route("**/api/**", lambda weg: weg.abort())


@when("die Verbindung wieder da ist")
def _(context):
    context.kontext.unroute("**/api/**")


@then("steht über der Wertung „{text}“")
def _(context, text):
    kasten = context.seite.locator("#ohneVerbindung")
    kasten.wait_for(state="visible", timeout=15000)
    assert text in kasten.inner_text(), kasten.inner_text()


@then("verdeckt der Hinweis keine Zahlentaste")
def _(context):
    unten = context.seite.evaluate("document.getElementById('ohneVerbindung').getBoundingClientRect().bottom")
    alle = tasten(context)
    assert min(t["oben"] for t in alle) >= unten
    assert max(t["oben"] + t["hoehe"] for t in alle) <= context.seite.viewport_size["height"]


@then("steht kein Hinweis auf eine fehlende Verbindung da")
def _(context):
    context.seite.locator("#ohneVerbindung").wait_for(state="hidden", timeout=15000)
    context.seite.get_by_text("Noch nicht übertragen").wait_for(state="hidden", timeout=15000)


@then("zählt kein Tipp, der beim Erscheinen des Hinweises schon unterwegs war")
def _(context):
    tippe = "document.querySelector('.saeule .ganze .taste').click(); return document.querySelectorAll('.saeule .taste.an').length;"
    zahl = context.seite.evaluate("() => { Z.netzFehler = true; Z.letzterKontakt = 1; zeigeVerbindung(); %s }" % tippe)
    assert zahl == 0, "der Tipp hat gezählt"
    context.seite.locator("#ohneVerbindung").wait_for(state="hidden", timeout=15000)  # die nächste Abfrage gelingt


@when("er alle Werte einträgt und absendet")
def _(context):
    seite = context.seite
    seite.wait_for_timeout(500)  # nach dem Verrutschen zählt ein Tipp erst wieder nach einem Moment
    for _ in range(10):  # Gruppe für Gruppe
        for i in range(seite.locator(".saeule").count()):
            saeule = seite.locator(".saeule").nth(i)
            saeule.locator(".ganze .taste", has_text=re.compile(r"^7$")).click()
            seite.locator(".saeule").nth(i).locator(".teile .taste", has_text=",50").click()
        knopf = seite.locator(".ajs-seite .haupt")
        letzte = "absenden" in knopf.inner_text()
        knopf.click()
        if letzte:
            return
        seite.wait_for_timeout(700)  # Sperre gegen Doppeltipp
    raise AssertionError("kein Absenden")


@then("steht „{da}“ da, aber nicht „{fehlt}“")
def _(context, da, fehlt):
    context.seite.get_by_text(da, exact=True).wait_for(timeout=15000)
    text = context.seite.locator("#wurzel").inner_text()
    assert fehlt not in text, text


@then("steht „{text}“ auf der Seite")
def _(context, text):
    assert text in context.seite.locator("#wurzel").inner_text()


@then("ist die Wertung abgesendet")
def _(context):
    context.seite.locator(".erledigt .zeichen", has_text="✓").wait_for(timeout=15000)


@then("ist jedes Feld „{auswahl}“ mindestens {breite:d} px breit, {hoehe:d} px hoch und {abstand:d} px vom nächsten entfernt")
def _(context, auswahl, breite, hoehe, abstand):
    context.seite.wait_for_selector(auswahl)
    felder = context.seite.evaluate("""(a) => [...document.querySelectorAll(a)].map(k => {
        const r = k.getBoundingClientRect(); return [r.left, r.top, r.right, r.bottom]; })""", auswahl)
    assert len(felder) > 1
    klein = [f for f in felder if f[2] - f[0] < breite or f[3] - f[1] < hoehe]
    assert not klein, "zu klein: %s" % klein
    for i, a in enumerate(felder):
        for b in felder[i + 1:]:
            weit = max(b[0] - a[2], a[0] - b[2], b[1] - a[3], a[1] - b[3])
            assert weit >= abstand, "nur %.1f px zwischen %s und %s" % (weit, a, b)


@when("er zweimal die Zurück-Taste drückt")
def _(context):
    for _ in range(2):
        context.seite.evaluate("history.back()")
        context.seite.wait_for_timeout(500)


@when("er neu lädt und die Rückfrage des Browsers verneint")
def _(context):
    with context.seite.expect_event("dialog", timeout=5000) as frage:
        context.seite.on("dialog", lambda d: d.dismiss())
        context.seite.evaluate("setTimeout(() => location.reload(), 0)")
    assert frage.value.type == "beforeunload", frage.value.type


@then("steht die Wertung noch da")
def _(context):
    assert context.seite.url.endswith("/digi"), context.seite.url
    assert context.seite.locator(".nummer").first.is_visible()


def lege_finger_auf(context):
    platz = context.seite.locator(".platz:enabled").first
    platz.wait_for()
    context.platz = platz.get_attribute("aria-label")
    r = platz.bounding_box()
    context.seite.evaluate("window.alt = document.querySelector('.platz:enabled')")
    context.seite.mouse.move(r["x"] + r["width"] / 2, r["y"] + r["height"] / 2)
    context.seite.mouse.down()


@when("er den Finger auf einen Platz legt und erst nach der nächsten Abfrage hebt")
def _(context):
    lege_finger_auf(context)
    context.seite.evaluate("abgleich()")
    context.seite.mouse.up()


@then("ist der Platz gesetzt")
def _(context):
    gesetzt = context.seite.locator(".platz[aria-pressed=true]")
    gesetzt.wait_for(timeout=2000)
    assert gesetzt.get_attribute("aria-label") == context.platz, gesetzt.get_attribute("aria-label")


@then("holt die Seite den aufgeschobenen Aufbau nach")
def _(context):
    context.seite.wait_for_timeout(300)
    assert context.seite.evaluate("!window.alt.isConnected && finger.size === 0 && !nachholen")


@when("die Turnierleitung die Runde sperrt, während sein Finger auf einem Platz liegt")
def _(context):
    lege_finger_auf(context)
    context.server.befehl("sperre 1")
    context.seite.evaluate("abgleich()")


@then("steht kein Platz mehr da")
def _(context):
    assert context.seite.locator(".platz").count() == 0
    context.seite.mouse.up()


def melde_an(context):
    context.kontext = context.browser.new_context(viewport={"width": 1280, "height": 800}, has_touch=True, locale="de-DE")
    context.seite = context.kontext.new_page()
    context.seite.goto("http://localhost:%d/digi" % context.server.port)
    for ziffer in context.server.pin["A"]:
        context.seite.get_by_role("button", name=ziffer, exact=True).click()


@given("der Wertungsrichter hat die Endrunde schon abgesendet")
def _(context):
    melde_an(context)
    context.seite.locator(".start").wait_for()
    antwort = context.seite.evaluate("""async () => {
        const r = aktiveRunde();
        const plaetze = r.startnummern.map((_, i) => i + 1);
        const x = await api("POST", "/api/digi/v1/runde/" + encodeURIComponent(r.freigabe) + "/absenden", {revision: 99, werte: r.taenze.map(() => plaetze), fest: [], unterschrift: [[10, 10, 400, 200, 10, 200]]});
        await api("POST", "/api/digi/v1/abmelden");
        return JSON.stringify([x.status, x.json]); }""")
    assert antwort.startswith("[200"), antwort
    context.kontext.close()


@when("er sich noch einmal anmeldet")
def _(context):
    melde_an(context)


@then("führt „Abmelden“ zurück zur PIN")
def _(context):
    context.seite.locator("#wurzel").get_by_role("button", name="Abmelden").click()
    context.seite.wait_for_timeout(700)  # Sperre gegen Doppeltipp
    context.seite.locator("#dialog").get_by_role("button", name="Abmelden").click()
    context.seite.get_by_role("button", name=context.server.pin["A"][0], exact=True).wait_for(timeout=5000)
    assert context.seite.evaluate("Z.sitzung === null")

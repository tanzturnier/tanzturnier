"""Das Programm, die nachgebauten Schnittstellen von DTV (ESV) und WDSF und das Gerät eines Wertungsrichters."""
import json
import os
import re
import sys
import urllib.error
import urllib.request

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "features"))
from pruefstand import Zeilenprozess, programm, umgebung  # noqa: E402

OHNE_PROXY = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def attrappe(name):
    """Pfad eines Testservers: aus der Umgebung (ctest) oder neben dem gebauten Programm."""
    pfad = os.environ.get(name.upper())
    if not pfad:
        pfad = os.path.join(os.path.dirname(programm()), "..", name.split("_")[0], name)
    if not os.path.exists(pfad):
        raise RuntimeError("%s fehlt (Umgebungsvariable %s): %s" % (name, name.upper(), pfad))
    return pfad


class Programm(Zeilenprozess):
    """tanzturnier --zertifizierung-pruefstand: das echte Hauptfenster, von außen bedient."""

    def __init__(self, ordner):
        super().__init__([programm(), "--zertifizierung-pruefstand"], os.path.join(ordner, "programm.log"), umgebung())
        self.fragen = []  # Rückfragen und Meldungen, die das Programm beim letzten Befehl gezeigt hat

    def roh(self, befehl, wert="", **mehr):
        antwort = super().roh(befehl, wert, **mehr)
        self.fragen = antwort.get("fragen", [])
        return antwort

    def stand(self):
        return self.tu("stand")["veranstaltung"]

    def lade(self, veranstaltung):
        self.tu("laden", veranstaltung=veranstaltung)

    def aendere(self, tue):
        """Veranstaltung holen, in Python ändern, wieder laden."""
        v = self.stand()
        tue(v)
        self.lade(v)


class Attrappe(Zeilenprozess):
    """esv_testserver oder wdsf_testserver; nur auf diesem Rechner, nie die echte Schnittstelle."""

    def __init__(self, name, ordner, zugang):
        super().__init__([attrappe(name), "0", *zugang], os.path.join(ordner, name + ".log"), umgebung())
        self.basis = re.search(r"http://[^\s,]+", self.lauf.stdout.readline()).group(0)

    def beende(self):
        self.lauf.terminate()  # läuft wie ein Server weiter, auch ohne Eingabe
        super().beende()

    def stelle(self, **was):
        return self.sende(was)

    def stand(self):
        return self.sende({})


class Netzgeraet:
    """Ein Gerät, das sich nicht an die Bedienung der Digi-Seite hält: Es spricht direkt mit dem Turnierrechner."""

    def __init__(self, port, name="netzgeraet"):
        self.basis = "http://127.0.0.1:%d/api/digi/v1/" % port
        self.name = name
        self.sitzung = None

    def hole(self, methode, pfad, inhalt=None):
        kopf = {"Content-Type": "application/json"}
        if self.sitzung:
            kopf["Authorization"] = "Bearer " + self.sitzung
        a = urllib.request.Request(self.basis + pfad, method=methode, headers=kopf,
                                   data=None if inhalt is None else json.dumps(inhalt).encode())
        try:
            with OHNE_PROXY.open(a, timeout=10) as r:
                return r.status, json.loads(r.read() or b"{}")
        except urllib.error.HTTPError as f:
            return f.code, json.loads(f.read() or b"{}")

    def anmelden(self, pin):
        status, antwort = self.hole("POST", "anmelden", {"pin": pin, "geraet": self.name, "ersetzen": True})
        assert status == 200, (status, antwort)
        self.sitzung = antwort["sitzung"]
        return antwort

    def runde(self):
        return self.hole("GET", "auftrag")[1]["runden"][0]


class Geraet:
    """Die Digi-Seite im echten Browser, bedient mit Tipps wie auf dem Tablet."""

    def __init__(self, browser, port):
        self.kontext = browser.new_context(viewport={"width": 820, "height": 1180}, has_touch=True, locale="de-DE")
        self.seite = self.kontext.new_page()
        self.adresse = "http://127.0.0.1:%d/digi" % port
        self.gesendet = []  # (Pfad, Inhalt) jeder Anfrage an den Turnierrechner
        self.seite.on("request", lambda r: self.gesendet.append((r.url, r.post_data or "")))
        self.seite.goto(self.adresse)

    def anmelden(self, pin, uebernehmen=False):
        for z in pin:
            self.seite.locator(".tastatur .taste", has_text=re.compile("^%s$" % z)).tap()
        if uebernehmen:  # auf einem anderen Gerät noch angemeldet
            knopf = re.compile("Dieses Gerät übernehmen|Take over on this device")  # bei der WDSF beginnt die Seite englisch
            self.warte_auf(knopf)
            self.tippe(knopf)
        self.seite.locator(".tastatur").wait_for(state="detached", timeout=10000)

    def text(self):
        return self.seite.locator("body").inner_text()

    def warte_auf(self, text):
        self.seite.get_by_text(text).first.wait_for(timeout=10000)

    def knopf(self, text):
        return self.seite.locator("button:visible", has_text=text).last

    def tippe(self, text):
        # Dialogknöpfe und „Bestätigen“ nehmen erst nach einer kurzen Pause wieder Tipps an (Schutz vor Doppeltipps).
        self.seite.wait_for_timeout(650)
        self.knopf(text).tap()

    def beginne(self):
        """Von der Startseite der Runde in den ersten offenen Tanz."""
        self.seite.locator(".start").wait_for(timeout=10000)
        self.seite.locator("#fuss .haupt").tap()

    def nummern(self):
        """Startnummern der gezeigten Seite in ihrer Reihenfolge."""
        return [int(t) for t in self.seite.locator(".kachel .nummer").all_inner_texts()]

    def kreuze_an(self, *nummern):
        for nr in nummern:
            self.seite.locator(".kachel .nummer", has_text=re.compile("^%d$" % nr)).tap()

    def angekreuzt(self):
        return [int(t) for t in self.seite.locator(".kachel.an .nummer").all_inner_texts()]

    def werte_tanz(self, *nummern):
        """Kreuze eines Tanzes auf einer Seite setzen und den Tanz bestätigen."""
        self.kreuze_an(*nummern)
        self.tippe("Tanz bestätigen")

    def tanz(self):
        return self.seite.locator("#kopfTanz").inner_text()

    def platzknopf(self, nummer, platz):
        return self.seite.locator('.platz[aria-label="Nr. %d, Platz %d"]' % (nummer, platz))

    def unterschreibe(self):
        svg = self.seite.locator(".unterschrift svg")
        feld = svg.bounding_box()
        for _ in range(50):  # None, solange die Seite das Feld gerade neu zeichnet
            if feld:
                break
            self.seite.wait_for_timeout(100)
            feld = svg.bounding_box()
        maus = self.seite.mouse
        maus.move(feld["x"] + 20, feld["y"] + 30)
        maus.down()
        maus.move(feld["x"] + feld["width"] * 0.6, feld["y"] + 60, steps=8)
        maus.move(feld["x"] + feld["width"] * 0.3, feld["y"] + 80, steps=8)
        maus.up()

    def dialog(self):
        return self.seite.locator("dialog, #dialog").inner_text()

    def schliesse(self):
        self.kontext.close()

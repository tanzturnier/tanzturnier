"""Verbindung zum Programm: JSON-Zeilen hin, JSON-Zeilen zurück."""
import json
import os
import subprocess
import urllib.error
import urllib.request


def programm():
    pfad = os.environ.get("TANZTURNIER")
    if not pfad or not os.path.exists(pfad):
        raise RuntimeError("Umgebungsvariable TANZTURNIER muss auf das gebaute Programm zeigen.")
    return pfad


def umgebung():
    e = dict(os.environ)
    e.setdefault("QT_QPA_PLATFORM", "offscreen")
    return e


class Zeilenprozess:
    """Ein Programm, das je JSON-Zeile auf der Eingabe eine JSON-Zeile ausgibt."""

    def __init__(self, aufruf, protokoll, umgebungsvariablen):
        self.fehlerdatei = open(protokoll, "w")
        self.lauf = subprocess.Popen(aufruf, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=self.fehlerdatei, env=umgebungsvariablen, text=True, encoding="utf-8")

    def sende(self, inhalt):
        self.lauf.stdin.write(json.dumps(inhalt) + "\n")
        self.lauf.stdin.flush()
        zeile = self.lauf.stdout.readline()
        if not zeile:
            self.fehlerdatei.flush()
            with open(self.fehlerdatei.name, encoding="utf-8", errors="replace") as d:
                raise RuntimeError("Das Programm ist beendet bei „%s“:\n%s" % (inhalt.get("befehl", ""), d.read()[-2000:]))
        return json.loads(zeile)

    def roh(self, befehl, wert="", **mehr):
        return self.sende({"befehl": befehl, "wert": wert, **mehr})

    def tu(self, befehl, wert="", **mehr):
        antwort = self.roh(befehl, wert, **mehr)
        assert "fehler" not in antwort, "%s %s: %s" % (befehl, wert, antwort["fehler"])
        return antwort

    def beende(self):
        self.lauf.stdin.close()
        try:
            self.lauf.wait(20)
        except subprocess.TimeoutExpired:
            self.lauf.kill()
            self.lauf.wait()
        self.fehlerdatei.close()


class Pruefstand(Zeilenprozess):
    def __init__(self, ordner, schirme=1):
        self.ordner = ordner
        self.nummer = 0
        e = umgebung()
        if schirme > 1:
            # Die Anzeige „offscreen“ kann mehrere Bildschirme nachstellen.
            plan = os.path.join(ordner, "schirme.json")
            with open(plan, "w") as d:
                json.dump({"screens": [{"name": "Schirm %d" % (i + 1), "x": 1920 * i, "y": 0, "width": 1920, "height": 1080}
                                       for i in range(schirme)]}, d)
            e["QT_QPA_PLATFORM"] = "offscreen:configfile=" + plan
        super().__init__([programm(), "--video-pruefstand"], os.path.join(ordner, "programm.log"), e)
        self.basis = None

    def stand(self):
        return self.tu("stand")

    def datei(self):
        self.nummer += 1
        return os.path.join(self.ordner, "bild-%03d.png" % self.nummer)

    def fern(self, pfad, schluessel="probe"):
        """Ein Befehl wie vom Stream Deck: (HTTP-Status, Inhalt)."""
        if self.basis is None:
            self.fernstart()
        oeffner = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with oeffner.open(self.basis + schluessel + "/" + pfad, timeout=10) as r:
                roh = r.read()
                return r.status, json.loads(roh) if roh else {}
        except urllib.error.HTTPError as f:
            roh = f.read()
            return f.code, json.loads(roh) if roh.strip().startswith(b"{") else {}

    def fernroh(self, pfad, schluessel="probe"):
        """Seite oder Bild der Bedienseite: (HTTP-Status, Typ, Inhalt)."""
        if self.basis is None:
            self.fernstart()
        oeffner = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with oeffner.open(self.basis + schluessel + "/" + pfad, timeout=10) as r:
                return r.status, r.headers.get("Content-Type", ""), r.read()
        except urllib.error.HTTPError as f:
            return f.code, f.headers.get("Content-Type", ""), f.read()

    def fernstart(self, freigabe=False):
        antwort = self.tu("fernsteuerung", freigabe=freigabe)
        self.adressen = antwort["adressen"]
        self.basis = "http://127.0.0.1:%d/video/" % antwort["port"]
        return antwort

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


class Pruefstand:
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
        self.fehlerdatei = open(os.path.join(ordner, "programm.log"), "w")
        self.lauf = subprocess.Popen([programm(), "--video-pruefstand"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=self.fehlerdatei, env=e, text=True, encoding="utf-8")
        self.basis = None

    def roh(self, befehl, wert="", **mehr):
        self.lauf.stdin.write(json.dumps({"befehl": befehl, "wert": wert, **mehr}) + "\n")
        self.lauf.stdin.flush()
        zeile = self.lauf.stdout.readline()
        if not zeile:
            self.fehlerdatei.flush()
            with open(self.fehlerdatei.name, encoding="utf-8", errors="replace") as d:
                raise RuntimeError("Das Programm ist beendet bei „%s“:\n%s" % (befehl, d.read()[-2000:]))
        return json.loads(zeile)

    def tu(self, befehl, wert="", **mehr):
        antwort = self.roh(befehl, wert, **mehr)
        assert "fehler" not in antwort, "%s %s: %s" % (befehl, wert, antwort["fehler"])
        return antwort

    def stand(self):
        return self.tu("stand")

    def datei(self):
        self.nummer += 1
        return os.path.join(self.ordner, "bild-%03d.png" % self.nummer)

    def fern(self, pfad, schluessel="probe"):
        """Ein Befehl wie vom Stream Deck: (HTTP-Status, Inhalt)."""
        if self.basis is None:
            self.basis = "http://127.0.0.1:%d/video/" % self.fernstart()["port"]
        oeffner = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with oeffner.open(self.basis + schluessel + "/" + pfad, timeout=10) as r:
                roh = r.read()
                return r.status, json.loads(roh) if roh else {}
        except urllib.error.HTTPError as f:
            roh = f.read()
            return f.code, json.loads(roh) if roh.strip().startswith(b"{") else {}

    def fernstart(self):
        antwort = self.tu("fernsteuerung")
        self.adressen = antwort["adressen"]
        return antwort

    def beende(self):
        self.lauf.stdin.close()
        try:
            self.lauf.wait(20)
        except subprocess.TimeoutExpired:
            self.lauf.kill()
        self.fehlerdatei.close()

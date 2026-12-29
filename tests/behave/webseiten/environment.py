"""Webserver mit dem Demo-Turniertag und ein echter Browser; Szenarien ändern den Turniertag vorher in der Datei."""
import copy
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "features"))
from pruefstand import programm, umgebung  # noqa: E402

from playwright.sync_api import sync_playwright  # noqa: E402


def testserver():
    pfad = os.environ.get("MONITOR_TESTSERVER") or os.path.join(os.path.dirname(programm()), "..", "server", "monitor_testserver")
    if not os.path.exists(pfad):
        raise RuntimeError("monitor_testserver fehlt (Umgebungsvariable MONITOR_TESTSERVER): " + pfad)
    return pfad


class Server:
    def __init__(self, ordner, veranstaltung):
        datei = os.path.join(ordner, "turniertag.tanz")
        with open(datei, "w", encoding="utf-8") as d:
            json.dump(veranstaltung, d, ensure_ascii=False)
        # Der Testserver belegt zwei benachbarte Ports; parallele Läufe können
        # sich einen wegnehmen. Dann mit neuen Ports noch einmal.
        for _ in range(5):
            if self._starte(datei):
                return
        raise RuntimeError("monitor_testserver startet nicht")

    def _starte(self, datei):
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        self.basis = "http://localhost:%d" % port
        self.lauf = subprocess.Popen([testserver(), str(port), "", "", datei], env=umgebung(),
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            if self.lauf.poll() is not None:
                return False
            try:
                socket.create_connection(("localhost", port), 1).close()
                time.sleep(0.1)  # endet er gleich wieder, antwortete ein anderer
                return self.lauf.poll() is None
            except OSError:
                time.sleep(0.05)
        self.beende()
        return False

    def beende(self):
        self.lauf.terminate()
        self.lauf.wait(10)


def before_all(context):
    context.ordner = tempfile.mkdtemp(prefix="tz-web-")
    datei = os.path.join(context.ordner, "demo.tanz")
    subprocess.run([programm(), "--demo-turniertag", "14:00", "--speichern", datei], env=umgebung(), check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
    with open(datei, encoding="utf-8") as d:
        context.demo = json.load(d)
    context.playwright = sync_playwright().start()
    pfad = os.environ.get("TZ_CHROMIUM") or ("/opt/pw-browsers/chromium" if os.path.exists("/opt/pw-browsers/chromium") else None)
    context.browser = context.playwright.chromium.launch(executable_path=pfad)


def before_scenario(context, scenario):
    context.veranstaltung = copy.deepcopy(context.demo)
    context.server = context.seite = context.kontext = None


def after_scenario(context, scenario):
    if context.kontext is not None:
        context.kontext.close()
    if context.server is not None:
        context.server.beende()


def after_all(context):
    context.browser.close()
    context.playwright.stop()
    shutil.rmtree(context.ordner, ignore_errors=True)

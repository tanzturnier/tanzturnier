"""Je Szenario eigene Rechner: Sie fallen aus, hängen oder verlieren das Netz, danach ist keiner mehr zu gebrauchen."""
import os
import shutil
import signal
import sys
import tempfile

sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), *weg) for weg in ((), ("..", "zertifizierung"), ("..", "zertifizierung", "steps"))]

from unterbau import Programm  # noqa: E402


def before_scenario(context, scenario):
    offen = [t for t in scenario.effective_tags if t.startswith(("offen", "vor_ort"))]
    if offen:  # wird nie als bestanden gezählt
        scenario.skip("%s: %s" % (offen[0], " ".join(scenario.description) or "nicht umgesetzt"))
        return
    context.ordner = tempfile.mkdtemp(prefix="tz-gross-")
    context.datei = os.path.join(context.ordner, "grossturnier.json")
    context.rechner, context.strecken = {}, []
    context.messwerte = []

    def starte(name):
        """Ein Rechner in der Halle: ein eigener Prozess mit eigenen Einstellungen."""
        ordner = os.path.join(context.ordner, name.replace(" ", "-"))  # nach einem Neustart derselbe: Er behält seine Einstellungen
        os.makedirs(ordner, exist_ok=True)
        os.environ.update(XDG_CONFIG_HOME=ordner, XDG_DATA_HOME=ordner)
        p = context.rechner[name] = Programm(ordner)
        p.tu("programmlizenz", module=["dtv", "wdsf"])
        p.tu("antworten", antworten=[], vorgabe=True)
        p.tu("entscheide", wahl="")
        return p
    context.starte = starte


def after_scenario(context, scenario):
    for p in getattr(context, "rechner", {}).values():
        if p.lauf.poll() is None:
            p.lauf.send_signal(signal.SIGCONT)
            p.lauf.kill()  # auch ein hängender Rechner geht aus
        p.lauf.wait()
        p.fehlerdatei.close()
    for s in getattr(context, "strecken", []):
        s.beende()
    for was, ist in getattr(context, "messwerte", []):
        print("  gemessen: %s: %s" % (was, ist))
    if getattr(context, "ordner", None) and os.environ.get("TZ_BILDER_BEHALTEN") != "1":
        shutil.rmtree(context.ordner, ignore_errors=True)

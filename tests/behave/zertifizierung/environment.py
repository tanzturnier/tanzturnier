"""Je Szenario ein Programm; ESV, WDSF und Browser nur, wenn ein Szenario sie braucht."""
import os
import shutil
import tempfile

from unterbau import Geraet, Programm


def before_all(context):
    context.playwright = context.browser = None


def before_feature(context, feature):
    context.ordner = tempfile.mkdtemp(prefix="tz-zert-")
    context.programm = context.esv = context.wdsf = None


def before_scenario(context, scenario):
    offen = [t for t in scenario.effective_tags if t.startswith("offen")]
    if offen:
        # Wird nie als bestanden gezählt: Die Anforderung ist nicht (ganz) umgesetzt.
        scenario.skip("offen: " + (" ".join(scenario.description) or "nicht umgesetzt"))
        return
    context.programm = Programm(context.ordner)
    # Sonst hält jedes Szenario seine Ports, und zwei Läufe nebeneinander finden keinen freien mehr. Zuerst angemeldet,
    # also zuletzt ausgeführt: Manche Schritte stellen beim Aufräumen noch Einstellungen im Programm zurück.
    context.add_cleanup(context.programm.beende)
    context.programm.tu("antworten", antworten=[], vorgabe=False)
    context.programm.tu("entscheide", wahl="")  # Regelfall, wenn der Ablauf eine Wahl lässt
    # Zeitweilige, echt geprüfte Programmlizenz; Szenarien zur Sperre stellen eine andere aus.
    context.programm.tu("programmlizenz", module=["dtv", "wdsf"])
    context.geraete = {}
    context.T = 0  # das Turnier, von dem ein Szenario ohne weitere Angabe spricht
    context.daten = {}


def after_scenario(context, scenario):
    # Jedes Szenario beginnt mit den erfundenen Daten der Nachbauten ab Werk.
    for name in ("esv", "wdsf"):
        if getattr(context, name, None) is not None:
            getattr(context, name).beende()
            context._root[name] = None
    for g in getattr(context, "geraete", {}).values():
        if isinstance(g, Geraet):
            g.schliesse()


def after_feature(context, feature):
    if os.environ.get("TZ_BILDER_BEHALTEN") != "1":
        shutil.rmtree(context.ordner, ignore_errors=True)


def after_all(context):
    if context.browser is not None:
        context.browser.close()
        context.playwright.stop()

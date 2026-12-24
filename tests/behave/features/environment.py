"""Startet je Funktionalität einen Prüfstand (tanzturnier --video-pruefstand)."""
import os
import shutil
import tempfile

from pruefstand import Pruefstand


def before_feature(context, feature):
    context.ordner = tempfile.mkdtemp(prefix="tz-behave-")
    context.stand = None


def before_scenario(context, scenario):
    if "hardware" in scenario.effective_tags:
        # Wird nie als bestanden gezählt: Das kann nur jemand am Gerät prüfen.
        scenario.skip("braucht das echte Gerät")
        return
    if "signal" in scenario.effective_tags:
        return
    if context.stand is None:
        context.stand = Pruefstand(context.ordner)
        context._root["stand"] = context.stand
    context.szenario = scenario.name


def after_feature(context, feature):
    if context.stand is not None:
        context.stand.beende()
    if os.environ.get("TZ_BILDER_BEHALTEN") != "1":
        shutil.rmtree(context.ordner, ignore_errors=True)

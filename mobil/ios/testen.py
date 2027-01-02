#!/usr/bin/env python3
"""Tests der Digi-App im Simulator, für die CI (docs/digi-app.md).

Auf den Rechnern von GitHub startet der Simulator manchmal nicht: Der Bau ist fertig, aber kein Test beginnt (2027-01-02).
Deshalb hat jeder Abschnitt seine eigene Grenze. Beginnt kein Test, folgt ein zweiter Versuch in einem frischen Simulator.
Sobald ein Test läuft, wird nichts wiederholt: Ein Fehler oder Hänger dort liegt an der App.
Der Simulator ist immer ein eigener und wird danach gelöscht.
"""
import json
import os
import signal
import subprocess
import sys
import tempfile
import threading
import time

EINHEIT = float(os.environ.get("DIGI_TEST_MINUTE", "60"))  # Sekunden je Minute, kürzer nur im Test dieses Skripts
BAU, START, BEGINN, GESAMT = 10, 5, 9, 14  # Minuten; üblich sind 1, 1 bis 2, 3 bis 5 und 6 bis 7
NICHT_BEGONNEN = 75


def sag(text):
    print(f"\n== {text}", flush=True)


def laufe(befehl, grenze, beginn=None):
    """Ausgang des Befehls; None, wenn er die Grenze überschritt, NICHT_BEGONNEN, wenn bis `beginn` kein Test lief."""
    p = subprocess.Popen(befehl, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", start_new_session=True)
    begonnen = threading.Event()

    def lies():
        for zeile in p.stdout:
            print(zeile, end="", flush=True)
            if "Test Suite '" in zeile and "started" in zeile:
                begonnen.set()

    leser = threading.Thread(target=lies, daemon=True)
    leser.start()
    anfang = time.monotonic()
    ergebnis = None
    while True:
        try:
            ergebnis = p.wait(timeout=min(1, EINHEIT / 10))
            leser.join(timeout=5)
            # Auch ein Abbruch vor dem ersten Test (Simulator verloren) sagt nichts über die App.
            return NICHT_BEGONNEN if ergebnis and beginn and not begonnen.is_set() else ergebnis
        except subprocess.TimeoutExpired:
            vergangen = (time.monotonic() - anfang) / EINHEIT
            if beginn and not begonnen.is_set() and vergangen > beginn:
                ergebnis = NICHT_BEGONNEN
            elif vergangen <= grenze:
                continue
        lage()  # vor dem Abbruch, danach ist nicht mehr zu sehen, woran es hing
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        p.wait()
        return ergebnis


def simctl(*args, grenze=1):
    """Ausgabe von simctl oder None. Auch simctl selbst kann hängen."""
    try:
        return subprocess.run(["xcrun", "simctl", *args], capture_output=True, text=True, check=True, timeout=max(10, grenze * EINHEIT)).stdout
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as e:
        print(f"simctl {args[0]}: {e} {getattr(e, 'stderr', None) or ''}", flush=True)
        return None


def neuer_simulator():
    """Kennung eines eigenen Simulators oder None, baugleich mit dem ersten vorhandenen iPhone."""
    liste = simctl("list", "devices", "available", "-j")
    geraete = json.loads(liste)["devices"] if liste else {}
    vorlage = next(((g["deviceTypeIdentifier"], system) for system, l in geraete.items() if "iOS" in system for g in l if "iPhone" in g["name"]), None)
    kennung = simctl("create", f"Digi-Test-{os.getpid()}", *vorlage) if vorlage else None
    return kennung.strip() if kennung else None


def lage():
    sag("Zustand des Rechners")
    # Die Stichprobe zeigt, wo der Hauptfaden der App steht. Ohne laufende App meldet sample nur das.
    for befehl, zeilen in ((["uptime"], 1), (["vm_stat"], 15), (["df", "-h", "/"], 2), (["ps", "-Arcwwwxo", "pid,%cpu,%mem,etime,comm"], 15),
                           (["sample", "Digi", "2", "-file", "/dev/stdout"], 300)):
        try:
            r = subprocess.run(befehl, capture_output=True, text=True, errors="replace", timeout=EINHEIT / 2)
            print("\n".join((r.stdout or r.stderr).splitlines()[:zeilen]), flush=True)
        except (OSError, subprocess.TimeoutExpired) as e:
            print(e, flush=True)


def main():
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    with tempfile.TemporaryDirectory(prefix="digi-tests-", ignore_cleanup_errors=True) as bau:
        gemeinsam = ["-project", "Digi.xcodeproj", "-scheme", "Digi", "-derivedDataPath", bau, "CODE_SIGNING_ALLOWED=NO"]
        sag("Bauen")
        ergebnis = laufe(["xcodebuild", "build-for-testing", "-destination", "generic/platform=iOS Simulator", "ONLY_ACTIVE_ARCH=YES",
                          f"ARCHS={os.uname().machine}", *gemeinsam], BAU)
        if ergebnis != 0:
            sag("Bau gescheitert" if ergebnis else "Bau nicht rechtzeitig fertig")
            return 1
        for versuch in (1, 2):
            sag(f"Simulator starten, Versuch {versuch}")
            kennung = neuer_simulator()
            try:
                if kennung and laufe(["xcrun", "simctl", "bootstatus", kennung, "-b"], START) == 0:
                    sag("Testen")
                    ergebnis = laufe(["xcodebuild", "test-without-building", "-destination", f"id={kennung}",
                                      "-parallel-testing-enabled", "NO", *gemeinsam], GESAMT, BEGINN)
                    if ergebnis == 0:
                        return 0
                    if ergebnis != NICHT_BEGONNEN:
                        sag("Tests gescheitert" if ergebnis else "Ein Test hängt")
                        return 1
                sag("Der Simulator ist nicht bereit, es lief kein Test")
            finally:
                if kennung:
                    simctl("shutdown", kennung)
                    simctl("delete", kennung)
        print("::error::Der Simulator startet auf diesem Rechner nicht, kein Test der App lief. Den Job wiederholen.", flush=True)
        return NICHT_BEGONNEN


if __name__ == "__main__":
    sys.exit(main())

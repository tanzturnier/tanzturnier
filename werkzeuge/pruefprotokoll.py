#!/usr/bin/env python3
"""Prüfprotokolle für die Zertifizierung aus einem echten Testlauf.

Liest die Tabellen in docs/anforderungen-dtv-2014.md, docs/anforderungen-esv-2015.md, docs/anforderungen-dtv.md,
docs/ueber-die-anforderungen.md und docs/anforderungen-wdsf.md, führt jede dort genannte Prüfung aus und schreibt
je Verband ein Protokoll, das des DTV in vier Teilen:
Punkt, Stand, Umsetzung, Prüfung, Ergebnis. Ergebnisse stammen nur aus dem Lauf;
fehlt eines, steht „nicht gelaufen“ da und das Programm endet mit Fehler.

    python3 werkzeuge/pruefprotokoll.py [--bau build/linux] [--ziel docs/nachweise]
"""
import argparse
import datetime
import json
import os
import platform
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

WURZEL = Path(__file__).resolve().parent.parent
UMGEBUNG = dict(os.environ, QT_QPA_PLATFORM="offscreen")
FUNKTION = re.compile(r"`(tst_\w+)::(\w+)`")
LAUF = re.compile(r"`ctest (\w+)`")
SELBST = re.compile(r"Selbsttest „([^“]+)“")


def tabellen(pfad, spalten):
    """Zeilen aller Tabellen, deren Kopf mit einer der gesuchten Spalten beginnt, als dict."""
    kopf = None
    for zeile in pfad.read_text(encoding="utf-8").split("\n"):
        if not zeile.startswith("|"):
            kopf = None
            continue
        zellen = [z.strip() for z in zeile.strip().strip("|").split("|")]
        if kopf is None:
            kopf = zellen if zellen[0] in spalten else []
        elif kopf and not zellen[0].startswith("--"):
            yield dict(zip(kopf, zellen))


def git(*a):
    return subprocess.run(["git", "-C", str(WURZEL), *a], capture_output=True, text=True).stdout.strip()


def junit(pfad):
    """{name: 'ok' | 'fehler' | 'uebersprungen'} aus einer JUnit-Datei; Datenzeilen zählen zur Funktion."""
    ergebnis = {}
    if not pfad.exists():
        return ergebnis
    for fall in ET.parse(pfad).getroot().iter("testcase"):
        name = fall.get("name").split("(")[0]
        neu = "fehler" if fall.find("failure") is not None or fall.find("error") is not None else \
              "uebersprungen" if fall.find("skipped") is not None else "ok"
        n, alt = ergebnis.get(name, (0, "ok"))
        ergebnis[name] = (n + 1, max(alt, neu, key=["ok", "uebersprungen", "fehler"].index))
    return ergebnis


def laufe(bau, verweise):
    """Führt die genannten Prüfungen aus: {verweis: (anzahl, stand)}."""
    ablage = Path(tempfile.mkdtemp(prefix="pruefprotokoll-"))
    alle = json.loads(subprocess.run(["ctest", "--test-dir", str(bau), "--show-only=json-v1"], capture_output=True, text=True, check=True).stdout)
    programme = {t["name"]: t["command"] for t in alle["tests"] if "command" in t}
    ergebnis = {}

    def programm(name):
        namen = sorted({v[1] for v in verweise if v[0] == name})
        datei = ablage / (name + ".xml")
        if name in programme:  # vollständig: Prüfungen eines Programms können aufeinander aufbauen
            subprocess.run([*programme[name], "-o", f"{datei},junitxml"], env=UMGEBUNG, cwd=bau, capture_output=True, timeout=900)
        da = junit(datei)
        for n in namen:
            ergebnis[(name, n)] = da.get(n, (0, "nicht gelaufen"))

    def lauf(_):
        datei = ablage / "ctest.xml"
        subprocess.run(["ctest", "--test-dir", str(bau), "-j2", "--output-junit", str(datei)], env=UMGEBUNG, capture_output=True, timeout=3000)
        da = junit(datei)
        for v in verweise:
            if v[0] == "ctest":
                ergebnis[v] = da.get(v[1], (0, "nicht gelaufen"))
        ergebnis["ctest"] = da

    def selbst(_):
        aus = subprocess.run([str(bau / "src/app/tanzturnier"), "--selbsttest"], env=UMGEBUNG, capture_output=True, timeout=1800)
        zeilen = re.findall(r"^\s*(ok|FEHLER)\s+(.*)$", (aus.stdout + aus.stderr).decode("utf-8", "replace"), re.M)
        for v in verweise:
            if v[0] == "selbst":
                treffer = [s for s, t in zeilen if t.startswith(v[1])]
                ergebnis[v] = (len(treffer), "nicht gelaufen" if not treffer else "fehler" if "FEHLER" in treffer else "ok")
        ergebnis["selbst"] = (sum(s == "ok" for s, _ in zeilen), [t for s, t in zeilen if s == "FEHLER"])

    with ThreadPoolExecutor(4) as pool:
        auftraege = [pool.submit(lauf, None), pool.submit(selbst, None)]
        auftraege += [pool.submit(programm, n) for n in sorted({v[0] for v in verweise} - {"ctest", "selbst"})]
        for a in auftraege:
            a.result()
    return ergebnis


def verweise(text):
    return [m.groups() for m in FUNKTION.finditer(text)] + [("ctest", m[1]) for m in LAUF.finditer(text)] + [("selbst", m[1]) for m in SELBST.finditer(text)]


DE = {"ok": "bestanden", "fehler": "NICHT BESTANDEN", "uebersprungen": "übersprungen", "nicht gelaufen": "nicht gelaufen", "keiner": "keine Prüfung"}
EN = {"ok": "passed", "fehler": "FAILED", "uebersprungen": "skipped", "nicht gelaufen": "not run", "keiner": "no test"}
STAND_EN = {"erfüllt": "met", "teilweise": "partly met", "abweichend": "deviates", "fehlt": "not met", "gegenstandslos": "not applicable",
            "nur mit WDSF klärbar": "to be clarified", "beschrieben": "described"}


def name(v, englisch):
    if v[0] == "ctest":
        return f"`{v[1]}`"
    if v[0] == "selbst":
        return f"{'UI self-test' if englisch else 'Selbsttest'} „{v[1]}“"
    return f"`{v[0]}::{v[1]}`"


def protokoll(titel, vorwort, zeilen, ergebnis, englisch, ebene="#"):
    w = EN if englisch else DE
    zaehler, aus, offen, gut = {}, [], [], True
    for z in zeilen:
        l = verweise(z["test"])
        stand = next((s for s in STAND_EN if z["stand"].startswith(s)), z["stand"])
        anzeige = STAND_EN.get(stand, stand) if englisch else stand
        zaehler[anzeige] = zaehler.get(anzeige, 0) + 1
        gut = gut and all(ergebnis[v][1] == "ok" for v in l)
        pruefung = "; ".join(f"{name(v, englisch)}: {w[ergebnis[v][1]]}" for v in l) or "–"
        aus.append(f"| {z['nr']} | {z['anforderung']} | {anzeige} | {z['umsetzung']} | {pruefung} |")
        if stand not in ("erfüllt", "beschrieben", "gegenstandslos"):
            offen.append(z["nr"])
    kopf = ("| No. | Requirement | Status | Implementation and remarks | Tests and results |" if englisch
            else "| Nr. | Anforderung | Stand | Umsetzung und Bemerkung | Prüfungen und Ergebnis |")
    satz = ", ".join(f"{n} {a}" for a, n in zaehler.items())
    text = [f"{ebene} {titel}", "", *vorwort, "", ("Result: " if englisch else "Ergebnis: ") + f"{len(zeilen)} " + ("items, " if englisch else "Punkte, ") + satz + ".", "",
            ("Items that are not fully met: " if englisch else "Nicht voll erfüllte Punkte: ") + (", ".join(offen) or "–") + ".", "", kopf, "|---|---|---|---|---|", *aus, ""]
    return "\n".join(text), gut


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bau", type=Path, default=WURZEL / "build/linux")
    p.add_argument("--ziel", type=Path, default=WURZEL / "docs/nachweise")
    a = p.parse_args()
    dtv14, esv15, dtv, mehr = ([{"nr": z["Nr."], "anforderung": z["Anforderung"] + (f" (gilt für {z['Gilt für']})" if "Gilt für" in z else ""), "stand": z["Stand"],
            "umsetzung": z.get("Befund") or re.sub(r"^\w+[ :(]*", "", z["Stand"]).rstrip(")") or "–", "test": z["Test"]}
           for z in tabellen(WURZEL / "docs" / datei, ["Nr."])] for datei in ("anforderungen-dtv-2014.md", "anforderungen-esv-2015.md", "anforderungen-dtv.md", "ueber-die-anforderungen.md"))
    englisch = {z["No."]: z for z in tabellen(WURZEL / "docs/nachweise/wdsf-points.md", ["No."])}
    wdsf = []
    for z in tabellen(WURZEL / "docs/anforderungen-wdsf.md", ["Nr."]):
        if "Prio" not in z:
            continue
        nr = re.search(r"\((\d+\.\d+)\)", z["Nr."])[1]
        prio = {"P": "must", "S": "should", "S*": "should", "O": "optional", "A": "action"}.get(z["Prio"])
        wdsf.append({"nr": nr, "anforderung": englisch[nr]["Requirement"] + (f" ({prio})" if prio else ""), "stand": z["Stand"],
                     "umsetzung": englisch[nr]["Implementation and remarks"], "test": z["Test"]})
    ergebnis = laufe(a.bau.resolve(), sorted({v for z in dtv14 + esv15 + dtv + mehr + wdsf for v in verweise(z["test"])}))
    ct, (gut_selbst, fehl_selbst) = ergebnis["ctest"], ergebnis["selbst"]
    schlecht = sorted(n for n, (_, s) in ct.items() if s == "fehler")
    zeit = datetime.datetime.now().astimezone().strftime("%Y-%m-%d %H:%M %Z")
    stand = git("rev-parse", "HEAD") + (" + uncommitted changes" if git("status", "--porcelain", "--", "src", "tests", "regelwerk") else "")
    maschine = f"{platform.system()} {platform.machine()}"
    de = [f"Lauf vom {zeit}, Programmstand `{stand}`, {maschine}. Erzeugt von `werkzeuge/pruefprotokoll.py`; die Ergebnisse stammen aus diesem Lauf.", "",
          f"Gesamtlauf: {len(ct)} Testprogramme, {len(ct) - len(schlecht)} ohne Fehler" + (f", fehlgeschlagen: {', '.join(schlecht)}" if schlecht else "")
          + f". Selbsttest der Oberfläche: {gut_selbst} Prüfungen bestanden" + (f", nicht bestanden: {'; '.join(fehl_selbst)}" if fehl_selbst else "") + "."]
    en = [f"Test run of {zeit}, program version `{stand}`, {maschine}. Created by `werkzeuge/pruefprotokoll.py`; the results come from this run.", "",
          f"Complete run: {len(ct)} test programs, {len(ct) - len(schlecht)} without errors" + (f", failed: {', '.join(schlecht)}" if schlecht else "")
          + f". Self-test of the user interface: {gut_selbst} checks passed" + (f", {len(fehl_selbst)} not passed (names in German): {'; '.join(fehl_selbst)}" if fehl_selbst else "") + "."]
    if hasattr(os, "geteuid") and os.geteuid() == 0 and any("schreibgeschützten Ordner" in f for f in fehl_selbst):
        de[-1] += " Der Lauf fand mit Administratorrechten statt; für diese gilt der Schreibschutz eines Ordners nicht, die Prüfung dazu kann deshalb hier nicht bestehen."
        en[-1] += " The run used administrator rights. A write-protected folder does not stop an administrator, so this check cannot pass here."
    a.ziel.mkdir(parents=True, exist_ok=True)
    eigen = "Die Anforderungen sind in eigenen Worten wiedergegeben."
    teile = [("Teil A: Anforderungen zur Zertifizierung von Turniersoftware im DTV, 07.04.2014", [eigen], dtv14),
             ("Teil B: ESV-Zertifizierung, Stufe 2, Fassung 1.6 vom 25.03.2015", [eigen + " Geprüft gegen einen Nachbau der ESV, nicht gegen das echte System."], esv15),
             ("Teil C: ESV-Zertifizierungsanforderungen, Version 2.0.0-SNAPSHOT vom 30.12.2017 (Entwurf)",
              [eigen + " Geprüft gegen einen Nachbau der ESV, nicht gegen das echte System."], dtv),
             ("Teil D: Leistungen über die Anforderungen hinaus", ["Eine Auswahl; jeder Punkt ist durch eine Prüfung belegt."], mehr)]
    kapitel = [protokoll(titel, vorwort, zeilen, ergebnis, False, "##") for titel, vorwort, zeilen in teile]
    dtv_text = "\n".join(["# Prüfprotokoll DTV-Zertifizierung", "", *de, "",
                          "Aufstiegspunkte und Laufzettel aus den drei Katalogen sind gegenstandslos: Ab 2027 ermittelt nur die ESV die Aufstiege (TSO E 8.3.1). "
                          "Widersprechen sich die Dokumente, gilt das neuere.", "", *(t for t, _ in kapitel)])
    texte = [("pruefprotokoll-dtv.md", dtv_text, all(g for _, g in kapitel)),
             ("test-report-wdsf.md", *protokoll("Test report for the WDSF certification", en + ["", "Requirements are given in our own words. The WDSF interface was tested against a simulated server only. "
              "Test names are in German because they refer to the source code."], wdsf, ergebnis, True))]
    gut = True
    for datei, text, ok in texte:
        (a.ziel / datei).write_text(text, encoding="utf-8")
        print(a.ziel / datei, "ok" if ok else "MIT FEHLERN")
        gut = gut and ok
    return 0 if gut else 1


if __name__ == "__main__":
    sys.exit(main())

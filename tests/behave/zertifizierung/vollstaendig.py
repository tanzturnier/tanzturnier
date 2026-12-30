"""Hat jeder Punkt der Zertifizierungskataloge ein Szenario, und passt es zum Stand in der Dokumentation?

Vergleicht die Nummern in docs/anforderungen-dtv.md, docs/anforderungen-dtv-2014.md, docs/anforderungen-esv-2015.md
und docs/anforderungen-wdsf.md mit den Tags @dtv-…, @dtv14-…, @esv15-… und @wdsf-…:
  erfüllt, beschrieben, gegenstandslos: mindestens ein Szenario, das läuft
  teilweise, abweichend:                mindestens eins, das offen ist
  fehlt:                                nur offene
"""
import glob
import os
import re
import sys

from behave.parser import parse_file

HIER = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HIER, "..", "..", "..", "docs")
STAENDE = ("erfüllt", "beschrieben", "gegenstandslos", "teilweise", "abweichend", "fehlt")


def einzeln(nummern):
    """„3.1, 3.2“ → 3.1 und 3.2; „2.10–2.10.2“ → 2.10, 2.10.1 und 2.10.2"""
    for teil in nummern.split(","):
        von, _, bis = teil.strip().partition("–")
        yield von
        if bis:
            yield from ("%s.%d" % (von, i) for i in range(1, int(bis.rsplit(".", 1)[1]) + 1))


def katalog(datei, muster):
    """Nummer → Stand aus den Tabellen; der Stand ist die erste Spalte, die mit einem der bekannten Wörter beginnt."""
    punkte = {}
    with open(os.path.join(DOCS, datei), encoding="utf-8") as f:
        for zeile in f:
            m = re.match(muster, zeile)
            if not m:
                continue
            spalten = [s.strip() for s in zeile.strip().strip("|").split("|")]
            stand = next((w for s in spalten[1:] for w in STAENDE if s.startswith(w)), None)
            for nr in einzeln(m.group(1)):
                punkte[nr] = stand
    return punkte


def szenarien(verband):
    """Nummer → [(offen, Ort)]"""
    je = {}
    maengel = []
    for pfad in sorted(glob.glob(os.path.join(HIER, verband, "*.feature"))):
        for s in parse_file(pfad).walk_scenarios():
            offen = "offen" in s.effective_tags
            ort = "%s:%d" % (os.path.relpath(pfad, HIER), s.line)
            nummern = {t.split("-", 1)[1] for t in s.effective_tags if t.startswith(verband + "-")}
            if not nummern:
                maengel.append("%s: ohne Nummer der Anforderung" % ort)
            if offen and not s.description:
                maengel.append("%s: offen ohne Begründung" % ort)
            for nr in nummern:
                je.setdefault(nr, []).append((offen, ort))
    return je, maengel


def pruefe(verband, datei, muster, mindestens):
    punkte = katalog(datei, muster)
    je, maengel = szenarien(verband)
    if len(punkte) < mindestens:
        maengel.append("%s: nur %d Punkte gelesen, erwartet mindestens %d" % (datei, len(punkte), mindestens))
    for nr, stand in punkte.items():
        name = "%s %s (%s)" % (verband.upper(), nr, stand)
        offen = [o for o, _ in je.get(nr, [])]
        if stand is None:
            maengel.append(name + ": Stand nicht erkannt")
        elif not offen:
            maengel.append(name + ": kein Szenario")
        elif stand == "fehlt" and not all(offen):
            maengel.append(name + ": ein Szenario läuft, die Dokumentation nennt den Punkt fehlend")
        elif stand in ("teilweise", "abweichend") and not any(offen):
            maengel.append(name + ": kein offenes Szenario nennt, was fehlt")
        elif stand in ("erfüllt", "beschrieben", "gegenstandslos") and any(offen):
            maengel.append(name + ": ein Szenario ist offen")
    maengel += ["%s: %s-%s steht nicht in %s" % (orte[0][1], verband, nr, datei) for nr, orte in je.items() if nr not in punkte]
    laufend = sum(not all(o for o, _ in je.get(nr, [(True, "")])) for nr in punkte)
    print("%s: %d Punkte, %d mit laufendem Szenario, %d nur offen" % (verband.upper(), len(punkte), laufend, len(punkte) - laufend))
    return maengel


if __name__ == "__main__":
    fehler = pruefe("dtv", "anforderungen-dtv.md", r"\| (\d+\.\d+[\d., –]*) \|", 49) \
        + pruefe("dtv14", "anforderungen-dtv-2014.md", r"\| (\d+\.\d+) \|", 32) \
        + pruefe("esv15", "anforderungen-esv-2015.md", r"\| (\d+\.\d+[ab]?) \|", 30) \
        + pruefe("wdsf", "anforderungen-wdsf.md", r"\| \d+ \((\d+\.\d+)\) \|", 71)
    print("\n".join(fehler))
    sys.exit(1 if fehler else 0)

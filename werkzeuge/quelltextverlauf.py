#!/usr/bin/env python3
"""Zeichnet, wie viele Zeilen Quelltext das Projekt im Lauf der Zeit hatte.

Aufruf:  python3 werkzeuge/quelltextverlauf.py [Zielordner] [Commit]
         (Vorgabe: build/quelltext, HEAD)

Gelesen wird nur die Git-Historie (Hauptlinie), nicht das Arbeitsverzeichnis.
Es gibt keinen gespeicherten Zwischenstand: Jeder Lauf rechnet alles neu, eine
geänderte Zählweise gilt damit rückwirkend. Gleicher Commit, gleiche Ausgabe.

Gezählt werden nicht leere Zeilen einschließlich Kommentaren. Nicht gezählt:
fremder Code (src/extern), Dokumentation, Daten, Übersetzungen, Bau- und
Paketskripte.

Ausgabe: verlauf-hell.svg, verlauf-dunkel.svg, README.md (Tabelle)
"""
import re
import subprocess
import sys
from datetime import datetime, timedelta
from html import escape
from pathlib import Path
from zoneinfo import ZoneInfo

ZONE = ZoneInfo("Europe/Berlin")
STUETZSTELLEN = 400  # höchstens so viele Commits werden ausgezählt

# Reihenfolge = Stapelung von unten nach oben, Farben (hell, dunkel) fest je Gruppe
GRUPPEN = [
    ("Fachlogik und Dienste", "#257de0", "#338ced"),
    ("Programmoberfläche", "#f47230", "#e76624"),
    ("Web und Mobil", "#00b894", "#00a888"),
    ("Tests", "#f2a600", "#d28e05"),
]
# Ohne .ts: Das sind hier Übersetzungen von Qt Linguist (XML), kein TypeScript.
ENDUNGEN = re.compile(
    r"\.(c|cc|cpp|h|hpp|m|mm|swift|kt|java|js|mjs|css|html|qml|vert|frag|py|feature)$")
MONATE = "Jan Feb März Apr Mai Juni Juli Aug Sep Okt Nov Dez".split()


def gruppe(pfad):
    """Nummer der Gruppe oder None, wenn die Datei nicht zählt."""
    if not ENDUNGEN.search(pfad) or pfad.startswith("src/extern/"):
        return None
    name = pfad.rsplit("/", 1)[-1]
    if (pfad.startswith("tests/") or name.startswith("tst_")
            or re.search(r"^mobil/.*tests?/", pfad, re.I)):
        return 3
    if pfad.startswith(("mobil/", "src/server/web/")):
        return 2
    if pfad.startswith("src/app/"):
        return 1
    return 0 if pfad.startswith("src/") else None


def git(*args):
    return subprocess.run(["git", *args], check=True, capture_output=True).stdout


def lies_verlauf(spitze):
    """[(Zeitpunkt, [Zeilen je Gruppe])], zeitlich aufsteigend."""
    if git("rev-parse", "--is-shallow-repository").strip() == b"true":
        sys.exit("Unvollständiger Klon: bitte mit ganzer Historie holen (fetch-depth: 0).")
    commits = []
    for zeile in git("log", "--first-parent", "--reverse", "--format=%ct %H", spitze).decode().split("\n"):
        if zeile:
            zeit, sha = zeile.split()
            # Uhren verschiedener Rechner: Zeit läuft auf der Hauptlinie nie rückwärts
            commits.append((max(int(zeit), commits[-1][0] if commits else 0), sha))
    # Je Zeitabschnitt nur der letzte Commit, damit der Aufwand begrenzt bleibt
    start, breite = commits[0][0], max(1, (commits[-1][0] - commits[0][0]) / STUETZSTELLEN)
    auswahl = {0: commits[0]}
    for c in commits[1:]:
        auswahl[1 + int((c[0] - start) / breite)] = c

    zeilen = {}
    leser = subprocess.Popen(["git", "cat-file", "--batch"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def zaehle(blob):
        if blob not in zeilen:
            leser.stdin.write(blob + b"\n")
            leser.stdin.flush()
            laenge = int(leser.stdout.readline().split()[2])
            inhalt = leser.stdout.read(laenge + 1)
            zeilen[blob] = sum(1 for z in inhalt.split(b"\n") if z.strip())
        return zeilen[blob]

    verlauf = []
    for zeit, sha in auswahl.values():
        summe = [0] * len(GRUPPEN)
        for eintrag in git("ls-tree", "-r", "-z", sha).split(b"\0"):
            if eintrag:
                kopf, pfad = eintrag.split(b"\t", 1)
                art, blob = kopf.split()[1:]
                g = gruppe(pfad.decode("utf-8", "replace"))
                if art == b"blob" and g is not None:
                    summe[g] += zaehle(blob)
        verlauf.append((datetime.fromtimestamp(zeit, ZONE), summe))
    leser.stdin.close()
    leser.wait()
    return verlauf


def zahl(n):
    return f"{n:,}".replace(",", ".")


def datum(t):
    return f"{t.day}. {MONATE[t.month - 1]} {t.year}"


def zeitmarken(von, bis):
    """[(Zeitpunkt, Beschriftung)]: Tage, Wochen, Monate oder Jahre, höchstens etwa zehn."""
    tage = (bis - von).total_seconds() / 86400
    marken = []
    t = von.replace(hour=0, minute=0, second=0, microsecond=0)
    if tage <= 70:
        schritt = 1 if tage <= 10 else 7
        t += timedelta(days=1 if schritt == 1 else 7 - t.weekday())
        while t <= bis:
            marken.append((t, f"{t.day}. {MONATE[t.month - 1]}"))
            t += timedelta(days=schritt)
        return marken
    monate = tage / 30.4
    schritt = next((s for s in (1, 2, 3, 6) if monate / s <= 10), 12 * max(1, round(monate / 120)))
    for m in range(von.year * 12 + von.month, bis.year * 12 + bis.month):
        if m % schritt == 0:
            t = datetime(m // 12, m % 12 + 1, 1, tzinfo=ZONE)
            text = str(t.year) if t.month == 1 else MONATE[t.month - 1]
            marken.append((t, text))
    return marken


def zeichne(verlauf, dunkel):
    flaeche, tinte, grau, gitter, achse = (
        ("#191919", "#efefef", "#9c9c9c", "#303030", "#474747") if dunkel
        else ("#ffffff", "#191919", "#666666", "#e7e7e7", "#c2c2c2"))
    B, H, L, R, O, U = 960, 480, 72, 210, 118, 40
    von, bis = verlauf[0][0], verlauf[-1][0]
    spanne = max(1.0, bis.timestamp() - von.timestamp())
    summe = sum(verlauf[-1][1])
    hoechst = max(1, max(sum(w) for _, w in verlauf))
    schritt = next(f * 10 ** e for e in range(12) for f in (1, 2, 5) if hoechst / (f * 10 ** e) <= 5)
    oben = schritt * -(-hoechst // schritt)

    def x(t):
        return L + (B - L - R) * (t.timestamp() - von.timestamp()) / spanne

    def y(n):
        return H - U - (H - O - U) * n / oben

    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {B} {H}" width="{B}" height="{H}" role="img" '
         f'font-family="system-ui, -apple-system, \'Segoe UI\', sans-serif" font-size="13">',
         f"<title>{zahl(summe)} Zeilen Quelltext, Stand {datum(bis)}</title>",
         f'<rect width="{B}" height="{H}" rx="8" fill="{flaeche}"/>',
         f'<text x="24" y="58" font-size="48" font-weight="600" fill="{tinte}">{zahl(summe)}</text>',
         f'<text x="24" y="84" fill="{grau}">Zeilen eigener Quelltext am {datum(bis)}, '
         "ohne Leerzeilen, fremden Code, Dokumentation und Daten</text>"]
    for n in range(0, oben + 1, schritt):
        s.append(f'<line x1="{L}" x2="{B - R}" y1="{y(n):.1f}" y2="{y(n):.1f}" stroke="{gitter if n else achse}"/>')
        s.append(f'<text x="{L - 10}" y="{y(n) + 4:.1f}" text-anchor="end" fill="{grau}">{zahl(n)}</text>')
    for t, text in zeitmarken(von, bis):
        s.append(f'<line x1="{x(t):.1f}" x2="{x(t):.1f}" y1="{H - U}" y2="{H - U + 5}" stroke="{achse}"/>')
        s.append(f'<text x="{x(t):.1f}" y="{H - U + 21}" text-anchor="middle" fill="{grau}">{text}</text>')

    def treppe(k):
        """Oberkante der untersten k Gruppen; ein Stand gilt bis zum nächsten Commit."""
        punkte, alt = [], None
        for t, werte in verlauf:
            neu = y(sum(werte[:k]))
            if alt is not None:
                punkte.append((x(t), alt))
            punkte.append((x(t), neu))
            alt = neu
        return punkte

    def pfad(punkte):
        return " ".join(f"{a:.1f},{b:.1f}" for a, b in punkte)

    for i, g in enumerate(GRUPPEN):
        s.append(f'<polygon points="{pfad(treppe(i + 1) + treppe(i)[::-1])}" fill="{g[1 + dunkel]}"/>')
    for i in range(1, len(GRUPPEN)):
        s.append(f'<polyline points="{pfad(treppe(i))}" fill="none" stroke="{flaeche}" stroke-width="2"/>')

    # Beschriftung rechts neben den Flächen, von unten nach oben mit Mindestabstand
    letzte, grenze = verlauf[-1][1], H - U - 14
    for i, g in enumerate(GRUPPEN):
        mitte = min(y(sum(letzte[:i]) + letzte[i] / 2), grenze)
        grenze = mitte - 40
        s.append(f'<rect x="{B - R + 14}" y="{mitte - 13:.1f}" width="10" height="10" rx="2" fill="{g[1 + dunkel]}"/>')
        s.append(f'<text x="{B - R + 31}" y="{mitte - 4:.1f}" fill="{tinte}">{escape(g[0])}</text>')
        s.append(f'<text x="{B - R + 31}" y="{mitte + 13:.1f}" fill="{grau}">{zahl(letzte[i])}</text>')
    return "\n".join(s + ["</svg>"]) + "\n"


def tabelle(verlauf):
    taeglich = (verlauf[-1][0] - verlauf[0][0]).days <= 62
    staende = {}
    for t, werte in verlauf:
        staende[datum(t) if taeglich else f"{MONATE[t.month - 1]} {t.year}"] = werte
    z = ["# Quelltext im Verlauf", "",
         "Automatisch erzeugt von `werkzeuge/quelltextverlauf.py`, nicht von Hand ändern.", "",
         "<picture>",
         '  <source media="(prefers-color-scheme: dark)" srcset="verlauf-dunkel.svg">',
         '  <img alt="Zeilen Quelltext im Verlauf" src="verlauf-hell.svg">',
         "</picture>", "",
         f"Nicht leere Zeilen, letzter Stand je {'Tag' if taeglich else 'Monat'}:", "",
         "| Stand | " + " | ".join(g[0] for g in GRUPPEN) + " | Gesamt |",
         "|---|" + "---:|" * (len(GRUPPEN) + 1)]
    for name, werte in reversed(staende.items()):
        z.append(f"| {name} | " + " | ".join(map(zahl, werte)) + f" | {zahl(sum(werte))} |")
    return "\n".join(z) + "\n"


def main():
    ziel = Path(sys.argv[1] if len(sys.argv) > 1 else "build/quelltext")
    verlauf = lies_verlauf(sys.argv[2] if len(sys.argv) > 2 else "HEAD")
    ziel.mkdir(parents=True, exist_ok=True)
    (ziel / "verlauf-hell.svg").write_text(zeichne(verlauf, False), encoding="utf-8")
    (ziel / "verlauf-dunkel.svg").write_text(zeichne(verlauf, True), encoding="utf-8")
    (ziel / "README.md").write_text(tabelle(verlauf), encoding="utf-8")
    print(f"{zahl(sum(verlauf[-1][1]))} Zeilen, {len(verlauf)} Stützstellen, Ausgabe in {ziel}")


if __name__ == "__main__":
    main()

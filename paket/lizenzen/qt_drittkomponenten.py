#!/usr/bin/env python3
"""Erzeugt lizenzen/qt-drittkomponenten.txt aus den qt_attribution.json eines
entpackten Qt-Quelltexts (qtbase). Nach jedem Wechsel der Qt-Fassung neu laufen lassen:

    curl -LO https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtbase-everywhere-src-6.8.3.tar.xz
    tar -xJf qtbase-everywhere-src-6.8.3.tar.xz
    python3 paket/lizenzen/qt_drittkomponenten.py qtbase-everywhere-src-6.8.3 > lizenzen/qt-drittkomponenten.txt

Weggelassen sind Teile, die nicht im ausgelieferten Programm landen: Bausystem,
Tests, Android, WebAssembly und der SQLite-Treiber.
"""
import glob
import json
import os
import re
import sys

WEG = re.compile(r"^(cmake/|util/(?!gradientgen)|src/testlib/|src/testinternal/|src/3rdparty/(android|gradle|wasm|sqlite)/)")


def text(pfad):
    with open(pfad, encoding="utf-8", errors="replace") as f:
        return f.read().strip("\n")


def main(quelle):
    lizenzen = os.path.join(quelle, "LICENSES")
    eintraege = []
    for datei in sorted(glob.glob(os.path.join(quelle, "**", "qt_attribution.json"), recursive=True)):
        rel = os.path.relpath(datei, quelle).replace(os.sep, "/")
        if WEG.match(rel):
            continue
        daten = json.loads(text(datei), strict=False)
        for e in daten if isinstance(daten, list) else [daten]:
            dateien = e.get("LicenseFile") or e.get("LicenseFiles") or []
            dateien = [dateien] if isinstance(dateien, str) else dateien
            texte = [text(os.path.normpath(os.path.join(os.path.dirname(datei), d))) for d in dateien]
            if not texte:  # Lizenz ohne eigene Datei: Standardtext aus LICENSES/
                for kennung in re.findall(r"[A-Za-z0-9.+-]+", e.get("LicenseId", "")):
                    p = os.path.join(lizenzen, kennung + ".txt")
                    if kennung not in ("AND", "OR", "WITH") and os.path.exists(p):
                        texte.append(text(p))
            copyright = e.get("Copyright", "")
            copyright = "\n".join(copyright) if isinstance(copyright, list) else copyright
            eintraege.append((e.get("Name", e.get("Id")), e.get("Version", ""), e.get("QtUsage", ""),
                              e.get("License", ""), e.get("LicenseId", ""), copyright.strip(), texte))

    version = re.search(r"qtbase-everywhere-src-([0-9.]+)", os.path.abspath(quelle))
    print("Fremde Bestandteile in Qt " + (version.group(1) if version else "") + " (qtbase)")
    print("Erzeugt mit paket/lizenzen/qt_drittkomponenten.py aus den qt_attribution.json von Qt.")
    print("Je nach Plattform ist nur ein Teil davon im Programm enthalten.\n")
    for name, ver, nutzung, lizenz, kennung, copyright, texte in eintraege:
        print("=" * 78)
        print(f"{name} {ver}".strip())
        print("=" * 78)
        if nutzung:
            print(" ".join(nutzung.split()))
        print(f"Lizenz: {lizenz} ({kennung})")
        if copyright:
            print(copyright)
        for t in texte:
            print("\n" + t)
        print()


if __name__ == "__main__":
    main(sys.argv[1])

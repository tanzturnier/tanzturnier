#!/usr/bin/env python3
"""Bedient das Steuerfenster der Videoausgabe und den Vorlageneditor wie ein Mensch.

Startet das Programm ohne sichtbare Fenster und schickt ihm Mausklicks und Tasten.
Nach jedem Befehl liegt ein Bildschirmfoto im Ordner (0001.png, 0002.png …).

  video-bedienen.py ORDNER start PROGRAMM      Programm starten
  video-bedienen.py ORDNER foto                Bildschirm ansehen
  video-bedienen.py ORDNER klick X Y [Ctrl|Shift|Alt]   auch doppelklick, rechtsklick
  video-bedienen.py ORDNER zeige X Y           Maus dorthin, wartet auf die Sprechblase
  video-bedienen.py ORDNER ziehe X Y X2 Y2 [Alt|Shift]
  video-bedienen.py ORDNER rad X Y N           Mausrad, N > 0 nach unten
  video-bedienen.py ORDNER tippe "Text"
  video-bedienen.py ORDNER taste Ctrl+Z        auch Return, Tab, Esc, Del, Left …
  video-bedienen.py ORDNER ende

„warte=MS“ am Ende eines Befehls verlängert die Pause vor dem Foto.
"""
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
from hashlib import sha1
from pathlib import Path

SCHIRM = {"screens": [{"name": "Probe", "x": 0, "y": 0, "width": 1680, "height": 1050,
                       "logicalDpi": 96, "logicalBaseDpi": 96, "dpr": 1}]}


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    ordner = Path(sys.argv[1]).resolve()
    was, rest = sys.argv[2], sys.argv[3:]
    ordner.mkdir(parents=True, exist_ok=True)
    # Der Pfad eines Unix-Sockels darf höchstens rund 100 Zeichen lang sein.
    sockel = str(Path(tempfile.gettempdir()) / f"tzb-{sha1(str(ordner).encode()).hexdigest()[:10]}")

    auftrag: dict = {}
    if rest and rest[-1].startswith("warte="):
        auftrag["warte"] = int(rest.pop()[6:])

    if was == "start":
        schirm = ordner / "schirm.json"
        schirm.write_text(json.dumps(SCHIRM), encoding="utf-8")
        umgebung = dict(os.environ, TANZTURNIER_FARBSCHEMA="hell", HOME=str(ordner / "Benutzer"),
                        CFFIXED_USER_HOME=str(ordner / "Benutzer"),
                        QT_QPA_PLATFORM=f"offscreen:configfile={schirm}")
        (ordner / "Benutzer" / "Documents").mkdir(parents=True, exist_ok=True)
        with open(ordner / "programm.log", "wb") as log:
            subprocess.Popen([rest[0], "--video-bedienen", sockel], env=umgebung, cwd=ordner / "Benutzer",
                             stdout=log, stderr=log, stdin=subprocess.DEVNULL, start_new_session=True)
        for _ in range(100):
            if os.path.exists(sockel):
                break
            time.sleep(0.1)
        auftrag.setdefault("warte", 1000)
        was = "foto"
    elif was in ("klick", "doppelklick", "rechtsklick", "zeige", "rad", "ziehe"):
        auftrag["x"], auftrag["y"] = int(rest[0]), int(rest[1])
        weiter = rest[2:]
        if was == "ziehe":
            auftrag["x2"], auftrag["y2"] = int(weiter[0]), int(weiter[1])
            weiter = weiter[2:]
        elif was == "rad":
            auftrag["n"] = int(weiter[0])
            weiter = weiter[1:]
        elif was == "zeige":
            auftrag.setdefault("warte", 1300)
        auftrag["mit"] = " ".join(weiter)
    elif was in ("tippe", "taste"):
        auftrag["text"] = rest[0]

    nummer = len(list(ordner.glob("[0-9][0-9][0-9][0-9].png"))) + 1
    bild = ordner / f"{nummer:04d}.png"
    auftrag.update(was=was, bild=str(bild))
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.settimeout(70)
        s.connect(sockel)
        s.sendall(json.dumps(auftrag).encode() + b"\n")
        antwort = s.makefile().readline()
    o = json.loads(antwort) if antwort else {}
    if "fehler" in o:
        print("Fehler:", o["fehler"])
        return 1
    print(bild)
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""Windows-Installer (paket/windows/tanzturnier.nsi) mit makensis und wine.

VA-6: Über ein laufendes Programm installiert, löschte er den nicht gesperrten Teil und brach dann ab.
Jetzt bricht er vor dem Löschen ab. Das Programm ist hier ein NSIS-Skript, das nur wartet.
VA-7: Im Paket liegt eine Anleitung für Anwender statt der README für Entwickler.
"""
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

WURZEL = Path(__file__).resolve().parent.parent
PAKET = WURZEL / "paket/windows"
MAKENSIS = os.environ.get("MAKENSIS", "makensis")
WINE = os.environ.get("WINE", "wine")

fehler = 0


def pruefe(ok, was):
    global fehler
    fehler += not ok
    print(("ok      " if ok else "FEHLER  ") + was, flush=True)


def nsis(*argumente):
    e = subprocess.run([MAKENSIS, "-V2", "-INPUTCHARSET", "UTF8", *map(str, argumente)], capture_output=True, text=True, errors="replace")
    if e.returncode:
        sys.exit("makensis: " + e.stdout + e.stderr)


liesmich = (PAKET / "LIESMICH.txt").read_text(encoding="utf-8-sig")
for wort in ("Windows 10", "64 Bit", "Administratorrechte", "Trotzdem ausführen", "Dokumente\\Tanzturnier\\Veranstaltungen", "zweites Ziel"):
    pruefe(wort in liesmich, f"LIESMICH.txt nennt „{wort}“")
for skript in ("bauen.ps1", "erstbau.ps1"):
    text = (PAKET / skript).read_text(encoding="utf-8-sig")
    pruefe(re.search(r"Copy-Item \(Join-Path \$PSScriptRoot 'LIESMICH.txt'\)", text) and "README.md" not in text, f"{skript} legt LIESMICH.txt statt README.md ins Paket")

with tempfile.TemporaryDirectory(prefix="tz-installer-") as t:
    t = Path(t)
    # Eigene Umgebung statt der geerbten: Mit manchen Variablen stürzt wine 9 beim Einrichten ab.
    umgebung = dict(PATH=os.environ["PATH"], WINEPREFIX=str(t / "wine"), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree=;mshtml=;winemenubuilder.exe=", HOME=str(t))

    def wine(*argumente):
        return subprocess.run([WINE, *map(str, argumente)], env=umgebung, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120).returncode

    (t / "warte.nsi").write_text('Unicode true\nRequestExecutionLevel user\nSilentInstall silent\nOutFile "tanzturnier.exe"\nSection\nSleep 120000\nSectionEnd\n')
    nsis(t / "warte.nsi")
    for fassung in ("alt", "neu"):
        app = t / fassung
        app.mkdir()
        (app / "tanzturnier.exe").write_bytes((t / "tanzturnier.exe").read_bytes())
        (app / f"{fassung}.txt").write_text(fassung)
        nsis(f"-DAPP_DIR={app}", f"-DOUT_FILE={t / (fassung + '.exe')}", PAKET / "tanzturnier.nsi")

    try:
        subprocess.run([WINE + "boot", "-i"], env=umgebung, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=180)
        ziel = t / "wine/drive_c/Program Files/Tanzturnier"
        inhalt = lambda: sorted(p.name for p in ziel.glob("*"))
        pruefe(wine(t / "alt.exe", "/S") == 0 and inhalt() == ["Uninstall.exe", "alt.txt", "tanzturnier.exe"], f"erste Installation {inhalt()}")
        # R2-VA-1: Eintrag unter „Apps“.
        pruefe(wine("reg", "query", "HKLM\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Tanzturnier", "/v", "UninstallString",
                    "/reg:32") == 0, "Eintrag unter „Apps“")

        laeuft = subprocess.Popen([WINE, str(ziel / "tanzturnier.exe")], env=umgebung, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(3)
        vorher = inhalt()
        code = wine(t / "neu.exe", "/S")
        pruefe(laeuft.poll() is None, "Programm lief dabei noch")
        pruefe(code != 0 and inhalt() == vorher, f"Installer bei laufendem Programm bricht ab und ändert nichts (Code {code}, {inhalt()})")
        code = wine(ziel / "Uninstall.exe", "/S", "_?=C:\\Program", "Files\\Tanzturnier")  # NSIS will den Pfad ohne Anführungszeichen
        pruefe(code != 0 and inhalt() == vorher, f"Deinstallieren bei laufendem Programm ebenso (Code {code}, {inhalt()})")

        wine("taskkill", "/F", "/IM", "tanzturnier.exe")
        laeuft.wait(timeout=30)
        code = wine(t / "neu.exe", "/S")
        pruefe(code == 0 and inhalt() == ["Uninstall.exe", "neu.txt", "tanzturnier.exe"], f"danach geht das Update durch (Code {code}, {inhalt()})")
    finally:
        subprocess.run([WINE + "server", "-k"], env=umgebung, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

sys.exit(1 if fehler else 0)

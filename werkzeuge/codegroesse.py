#!/usr/bin/env python3
"""Prüft, dass Funktionen und Klassen nicht weiter wachsen (docs/codegroesse.md).

  werkzeuge/codegroesse.py [--gegen REF]   prüfen; mit REF nur, was sich seitdem geändert hat
  werkzeuge/codegroesse.py --einfrieren    Liste nach dem Verkleinern oder Verschieben nachziehen

Was beim Einführen schon zu groß war, steht mit seinem Wert in werkzeuge/codegroesse.txt. Es darf
schrumpfen, aber nicht wachsen. --einfrieren senkt Werte und trägt Verschobenes um, hebt aber nie an.
Gemessen wird mit clang-tidy im Bauordner (Umgebung: TZ_BAU, CLANG_TIDY, JOBS). Verbindlich sind nur
Werte vom selben System und derselben Hauptversion, mit der die Liste entstand; sonst sind es Hinweise.
Ende: 0 in Ordnung oder nur Hinweise, 1 zu groß, 2 so nicht messbar
"""
import argparse, collections, concurrent.futures, glob, json, os, platform, re, shutil, subprocess, sys, tempfile

ZEILEN, KOMPLEX, KLASSE = 80, 25, 1000
KLASSE_LUFT = 0.02  # Eine eingefrorene Klasse darf für kleine Korrekturen so viel über ihrem Wert liegen.
LISTE = "werkzeuge/codegroesse.txt"
AUSGENOMMEN = re.compile(r"/extern/|/tst_|selbsttest|probe\.(cpp|h)$|/demo\.(cpp|h)$")
MASSE = {"zeilen": "Zeilen", "komplex": "Komplexität", "klasse": "Zeilen in der Klasse"}
KONFIG = json.dumps({
    "Checks": "-*,readability-function-size,readability-function-cognitive-complexity",
    "CheckOptions": {
        "readability-function-size.LineThreshold": str(ZEILEN),
        "readability-function-size.StatementThreshold": "none",
        "readability-function-size.BranchThreshold": "none",
        "readability-function-cognitive-complexity.Threshold": str(KOMPLEX),
        "readability-function-cognitive-complexity.DescribeBasicIncrements": "false",
        "readability-function-cognitive-complexity.IgnoreMacros": "true",
    }})


def git(*a, pruefen=True):
    return subprocess.run(["git", *a], capture_output=True, text=True, check=pruefen).stdout


def im_umfang(datei):
    return datei.startswith("src/") and datei.endswith((".cpp", ".h", ".mm")) and not AUSGENOMMEN.search(datei)


# --- Messen ---------------------------------------------------------------------------------

def lies_ausgabe(text, datei):
    """Werte aus der Ausgabe von clang-tidy: [(Maß, Datei, Name, Wert, Zeile)]"""
    werte, name = [], None
    for z in text.splitlines():
        m = re.match(r"(.+?):(\d+):\d+: (?:warning|note): (.*)", z)
        if not m or not m[1].endswith(datei):
            continue
        nr, t = int(m[2]), m[3]
        if a := re.match(r"(?:function '(.+)'|lambda) has cognitive complexity of (\d+)", t):
            werte.append(("komplex", datei, a[1] or "(lambda)", int(a[2]), nr))
        elif a := re.match(r"function '(.+)' exceeds recommended size", t):
            name = a[1]
        elif (a := re.match(r"(\d+) lines including", t)) and name:
            werte.append(("zeilen", datei, name, int(a[1]), nr))
    return werte


def miss_klassen(quellen):
    """Zeilen aller außerhalb der Klasse ausgeschriebenen Methoden, über alle Dateien zusammen."""
    kopf = re.compile(r"(?=\S)(?:[\w:<>,&*\[\] ]+?[ &*]+)?(?:\w+::)*([A-Z]\w*)::(?:~?\w+|operator[^(]+)\(")
    summe, ort = collections.Counter(), {}
    for datei, text in quellen:
        klasse = None
        for nr, z in enumerate(text.splitlines(), 1):
            if klasse is None and (m := kopf.match(z)) and not z.rstrip().endswith(";"):
                klasse = m[1]
                ort.setdefault(klasse, (datei, nr))
            if klasse:
                summe[klasse] += 1
            if z.startswith("}") or (klasse and z.startswith("{") and z.rstrip().endswith("}")):
                klasse = None
    return [("klasse", "-", k, n, 0) for k, n in summe.items() if n > KLASSE]


def finde_clang_tidy():
    kandidaten = [os.environ.get("CLANG_TIDY"), "/opt/homebrew/opt/llvm/bin/clang-tidy",
                  "/usr/local/opt/llvm/bin/clang-tidy", shutil.which("clang-tidy")]
    return next((k for k in kandidaten if k and os.access(k, os.X_OK)), None)


def umgebung(programm):
    v = subprocess.run([programm, "--version"], capture_output=True, text=True).stdout
    return f"{platform.system()} {re.search(r'version (\d+)', v)[1]}"


def kompilierdatenbank(bau, ordner):
    roh = subprocess.run(["ninja", "-C", bau, "-t", "compdb"], capture_output=True, text=True, check=True).stdout
    wurzel, ergebnis = os.getcwd() + "/", {}
    for e in json.loads(roh[roh.index("["):]):
        datei = os.path.normpath(os.path.join(e["directory"], e["file"]))
        if " -c " not in e["command"] or not datei.startswith(wurzel + "src/") or "cmake_pch" in datei:
            continue
        # Der vorübersetzte Kopf gehört dem Compiler des Baus, clang-tidy kann ihn nicht lesen.
        e["command"] = re.sub(r"-Xclang -include-pch -Xclang \S+|-Winvalid-pch", "", e["command"])
        ergebnis.setdefault(datei[len(wurzel):], dict(e, file=datei))
    with open(os.path.join(ordner, "compile_commands.json"), "w") as f:
        json.dump(list(ergebnis.values()), f)
    return set(ergebnis)


def miss_funktionen(programm, bau, dateien):
    """Liefert (Werte, gemessene Dateien, nicht messbare Dateien)."""
    sdk = []
    if sys.platform == "darwin":
        pfad = subprocess.run(["xcrun", "--show-sdk-path"], capture_output=True, text=True, check=True).stdout.strip()
        sdk = ["--extra-arg=-isysroot" + pfad]
    with tempfile.TemporaryDirectory() as ordner:
        gebaut = kompilierdatenbank(bau, ordner)

        def eine(datei):
            # Für Köpfe leitet clang-tidy den Aufruf aus einer benachbarten Quelldatei ab.
            if not datei.endswith(".h") and datei not in gebaut:
                return datei, None
            r = subprocess.run(["nice", programm, "--quiet", "--config=" + KONFIG, "-p", ordner, *sdk, os.path.abspath(datei)],
                               capture_output=True, text=True)
            fehler = r.returncode or re.search(r": (fatal )?error: ", r.stdout)
            return datei, None if fehler else lies_ausgabe(r.stdout, datei)

        jobs = int(os.environ.get("JOBS") or max(1, (os.cpu_count() or 4) - 2))
        with concurrent.futures.ThreadPoolExecutor(jobs) as p:
            alle = list(p.map(eine, dateien))
    werte = [w for _, l in alle if l for w in l]
    return werte, {d for d, l in alle if l is not None}, {d: d in gebaut for d, l in alle if l is None}


# --- Liste und Vergleich --------------------------------------------------------------------

def lies_liste(text):
    """{(Maß, Datei, Name): [Werte, größter zuerst]} und die Umgebung, in der gemessen wurde"""
    eintraege, womit = collections.defaultdict(list), None
    for z in text.splitlines():
        if z.startswith("# gemessen mit: "):
            womit = z.split(": ", 1)[1]
        elif z and not z.startswith("#"):
            mass, datei, name, wert = z.split("\t")
            eintraege[mass, datei, name].append(int(wert))
    return {k: sorted(v, reverse=True) for k, v in eintraege.items()}, womit


def schreibe_liste(eintraege, womit):
    zeilen = sorted("\t".join([*k, str(w)]) for k, v in eintraege.items() for w in v)
    return ("# Altbestand zu großer Funktionen und Klassen (docs/codegroesse.md). Nicht von Hand ändern:\n"
            "# werkzeuge/codegroesse.py --einfrieren senkt Werte, angehoben wird nie.\n"
            f"# gemessen mit: {womit}\n" + "\n".join(zeilen) + "\n")


def erlaubt(mass, alt):
    return int(alt * (1 + KLASSE_LUFT)) if mass == "klasse" else alt


def vergleiche(werte, eintraege, gemessen, gibt_es=os.path.exists):
    """Hält Messwerte gegen die Liste.

    Liefert (Verstöße, neue Liste, verschobene Werte). Eine Funktion gilt als verschoben, wenn ein
    gleichnamiger Eintrag aus einer anderen Datei übrig ist, die auch gemessen wurde oder weg ist.
    """
    funde = collections.defaultdict(list)
    for mass, datei, name, wert, nr in werte:
        funde[mass, datei, name].append((wert, nr))
    frei, neu, rest = collections.defaultdict(list), collections.defaultdict(list), []
    for k, alte in eintraege.items():
        if not (k[0] == "klasse" or k[1] in gemessen or not gibt_es(k[1])):
            neu[k] = list(alte)  # nicht angesehen, bleibt stehen
    for k in set(funde) | {k for k in eintraege if k not in neu}:
        alte = list(eintraege.get(k, []))
        for wert, nr in sorted(funde.get(k, []), reverse=True):
            # den kleinsten Eintrag nehmen, der reicht, damit große für große übrig bleiben
            passend = min((a for a in alte if wert <= erlaubt(k[0], a)), default=None)
            if passend is None:
                rest.append((k, wert, nr, max(alte, default=None)))
            else:
                alte.remove(passend)
                neu[k].append(min(wert, passend))
        frei[k[0], k[2]] += alte
    verstoesse, verschoben = [], []
    for k, wert, nr, alt in sorted(rest, key=lambda r: (-r[1], r[0])):
        pool = frei[k[0], k[2]] if k[0] != "klasse" else []
        passend = min((a for a in pool if wert <= a), default=None)
        if passend is None:
            verstoesse.append((k, wert, nr, alt))
        else:
            pool.remove(passend)
            neu[k].append(wert)
            verschoben.append((k, wert, nr, passend))
    return verstoesse, {k: sorted(v, reverse=True) for k, v in neu.items() if v}, verschoben


def angehoben(eigene, alt, werte):
    """Einträge der eigenen Liste, die weder der alte Stand noch eine Messung deckt, als Verstöße"""
    gemessen, ergebnis = collections.defaultdict(list), []
    for mass, datei, name, wert, _ in werte:
        gemessen[mass, datei, name].append(wert)
    for k, neue in eigene.items():
        alte = list(alt.get(k, []))
        for w in neue:
            passend = min((a for a in alte if w <= a), default=None)
            if passend is not None:
                alte.remove(passend)
            elif w not in gemessen[k]:
                ergebnis.append((k, w, 0, max(alt.get(k, []), default=None)))
    return ergebnis


def beschreibe(k, wert, nr, alt):
    mass, datei, name = k
    grenze = {"zeilen": ZEILEN, "komplex": KOMPLEX, "klasse": KLASSE}[mass]
    ort = f"Klasse {name}" if mass == "klasse" else f"{datei}:{nr} {name}"
    return f"  {ort}: {wert} {MASSE[mass]}, " + (f"eingefroren bei {alt}" if alt else f"Grenze {grenze}")


# --- Ablauf ---------------------------------------------------------------------------------

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--gegen", metavar="REF", help="nur seit REF geänderte Dateien, mit der Liste von REF als Maßstab")
    p.add_argument("--einfrieren", action="store_true", help="Liste nachziehen (nur senken und umtragen)")
    a = p.parse_args()
    os.chdir(git("rev-parse", "--show-toplevel").strip())
    bau = os.environ.get("TZ_BAU") or ("build/mac" if sys.platform == "darwin" else "build/linux")

    alle = [d for d in git("ls-files", "-co", "--exclude-standard", "src").splitlines() if im_umfang(d) and os.path.exists(d)]
    dateien = alle
    if a.gegen:
        basis = git("merge-base", a.gegen, "HEAD").strip()
        geaendert = set(git("diff", "--name-only", "--no-renames", basis).splitlines())
        dateien = [d for d in alle if d in geaendert]
        if not any(im_umfang(d) for d in geaendert) and LISTE not in geaendert:
            print("Kein Programmcode geändert.")
            return 0

    programm = finde_clang_tidy()
    if not programm:
        print("HINWEIS: clang-tidy fehlt (Mac: brew install llvm), die Codegröße wurde NICHT geprüft.")
        return 2 if a.einfrieren else 0
    hier = umgebung(programm)
    eigene, womit = {}, None
    if os.path.exists(LISTE):
        with open(LISTE, encoding="utf-8") as f:
            eigene, womit = lies_liste(f.read())
    erste = womit is None
    if not a.einfrieren and erste:
        print(f"{LISTE} fehlt.", file=sys.stderr)
        return 2
    verbindlich = erste or womit == hier
    if a.einfrieren and not verbindlich:
        print(f"Die Liste wurde mit „{womit}“ gemessen, hier ist „{hier}“. So lässt sie sich nicht nachziehen.", file=sys.stderr)
        return 2
    if not glob.glob(bau + "/build.ninja"):
        print(f"Kein Ninja-Bauordner {bau} (docs/bauen.md). Anderer Ordner: TZ_BAU=…", file=sys.stderr)
        return 2

    werte, gemessen, offen = miss_funktionen(programm, bau, dateien)
    kaputt = [d for d, gebaut in offen.items() if gebaut]
    if kaputt:
        print("Nicht messbar (zuerst bauen?):\n  " + "\n  ".join(kaputt), file=sys.stderr)
        return 2
    if offen:
        print(f"Nicht gemessen (nicht allein übersetzbar oder nur auf anderen Systemen gebaut): {', '.join(sorted(offen))}")
    quellen = []
    for d in alle:
        with open(d, encoding="utf-8", errors="replace") as f:
            quellen.append((d, f.read()))
    werte += miss_klassen(quellen)

    if a.einfrieren:
        if erste:
            neu = collections.defaultdict(list)
            for mass, datei, name, wert, _ in werte:
                neu[mass, datei, name].append(wert)
            verstoesse = []
        else:
            verstoesse, neu, _ = vergleiche(werte, eigene, gemessen)
        with open(LISTE, "w", encoding="utf-8") as f:
            f.write(schreibe_liste(neu, hier))
        print(f"{LISTE}: {sum(map(len, neu.values()))} Einträge")
    else:
        verstoesse, _, verschoben = vergleiche(werte, eigene, gemessen)
        if a.gegen and (alt := git("show", f"{basis}:{LISTE}", pruefen=False)):
            # Maßstab ist die Liste von dort: Wer die eigene anhebt, gewinnt nichts.
            alt = lies_liste(alt)[0]
            bekannt = {v[:3] for v in verstoesse}
            verstoesse += [v for v in vergleiche(werte, alt, gemessen)[0] if v[:3] not in bekannt]
            if zu_hoch := angehoben(eigene, alt, werte):
                print(f"In {LISTE} angehoben, das ist nicht erlaubt:")
                print("\n".join(beschreibe(*v) for v in zu_hoch))
                return 1
        if verschoben and not verstoesse:
            print("Verschoben, aber noch nicht umgetragen:")
            print("\n".join(beschreibe(*v) for v in verschoben))
            print("Bitte werkzeuge/codegroesse.py --einfrieren starten und die Liste mit einchecken.")
            return 1 if verbindlich else 0
    if verstoesse:
        print("Zu groß geworden:")
        print("\n".join(beschreibe(*v) for v in verstoesse))
        print("Aufteilen statt verlängern, am besten in Teile, die ohne Oberfläche testbar sind (docs/codegroesse.md).")
        if not verbindlich:
            print(f"Nur ein Hinweis: Die Liste gilt für „{womit}“, gemessen wurde mit „{hier}“.")
            return 0
        return 1
    print(f"Codegröße in Ordnung ({len(gemessen)} Dateien gemessen).")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Erzeugt die mitgelieferten Videovorlagen aus den Originalgrafiken der Verbände (README.md).

Aufruf:  erzeugen.py [ORDNER]
Ohne ORDNER bleiben die Bilder, wie sie sind, und nur die Layouts entstehen neu.
ORDNER enthält je Satz einen Unterordner mit den PNG in ihren Originalnamen:
wdsf-grandslam, wdsf-world-european, wdsf-open, wdsf-pd, dtv.
Braucht Pillow und numpy. Lage und Größe im Raster 1920 x 1080.
"""
import hashlib, io, json, re, sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HIER = Path(__file__).parent
SEMI, EXTRA = "Barlow Semi Condensed", "Barlow ExtraCondensed"
SCHRIFTEN = [{"name": n, "datei": n} for n in ("BarlowSemiCondensed-Regular.ttf", "BarlowSemiCondensed-SemiBold.ttf", "BarlowSemiCondensed-Bold.ttf", "BarlowExtraCondensed-Regular.ttf")]


class Bilder:
    """Bereinigt: fast Durchsichtiges (Alpha bis 2) wird ganz durchsichtig, der leere Rand fällt weg."""

    def __init__(self, quelle, ziel):
        self.quelle, self.ziel, self.liste = quelle, ziel, {}
        if not quelle:  # die Bilder von hier, schon bereinigt
            for b in json.loads((ziel / "vorlage.json").read_text(encoding="utf-8"))["bilder"]:
                roh = (ziel / b["datei"]).read_bytes()
                if hashlib.sha256(roh).hexdigest() != b["kennung"]:
                    sys.exit(f"{ziel / b['datei']} passt nicht zu ihrer Kennung in vorlage.json")
                self.liste[b.get("original", b["datei"])] = b | {"groesse": Image.open(io.BytesIO(roh)).size}
            return
        ziel.mkdir(exist_ok=True)
        for alt in [*ziel.glob("*.png"), *ziel.glob("*.jpg")]:
            alt.unlink()

    def gezeichnet(self, name, male):
        """Ein Bild, das kein Original der Verbände ist: `male()` liefert es, wenn es noch fehlt."""
        if name not in self.liste:
            bild = male()
            puffer = io.BytesIO()
            bild.save(puffer, "PNG", optimize=True)
            (self.ziel / name).write_bytes(puffer.getvalue())
            self.liste[name] = {"kennung": hashlib.sha256(puffer.getvalue()).hexdigest(), "datei": name, "x": 0, "y": 0, "breite": bild.width, "hoehe": bild.height, "groesse": bild.size}

    def __call__(self, name, x=0, y=0, k=1.0, **mehr):
        if name not in self.liste:
            pfad = self.quelle / name
            bild = Image.open(pfad)
            links = oben = 0
            roh, voll = pfad.read_bytes(), bild.size
            if bild.mode == "RGBA":
                a = np.array(bild)
                a[a[..., 3] <= 2] = 0
                bild = Image.fromarray(a)
                links, oben, rechts, unten = bild.getbbox()
                bild = bild.crop((links, oben, rechts, unten))
                puffer = io.BytesIO()
                bild.save(puffer, "PNG", optimize=True)
                roh = puffer.getvalue()
            datei = re.sub(r"[^a-z0-9]+", "-", pfad.stem.lower().replace("+", " plus ")).strip("-") + pfad.suffix.lower()
            (self.ziel / datei).write_bytes(roh)
            self.liste[name] = {"kennung": hashlib.sha256(roh).hexdigest(), "datei": datei, "original": name, "x": links, "y": oben, "breite": voll[0], "hoehe": voll[1], "groesse": bild.size}
        b = self.liste[name]
        return dict({"art": "bild", "name": Path(name).stem, "x": x + b["x"] * k, "y": y + b["y"] * k, "b": b["groesse"][0] * k,
                     "h": b["groesse"][1] * k, "bild": b["kennung"], "einpassen": "strecken", "bewegung": "wischen", "richtung": "links",
                     "dauer": 450}, **mehr)

    def eintraege(self):
        return [{s: w for s, w in b.items() if s != "groesse"} for b in self.liste.values()]


def text(name, x, y, b, h, inhalt, groesse, farbe, ausrichtung="links", **mehr):
    return dict({"art": "text", "name": name, "x": x, "y": y, "b": b, "h": h, "text": inhalt, "groesse": groesse, "kleinste": max(18, round(groesse * (0.75 if name == "Name" else 0.62))),
                 "farbe": farbe, "ausrichtung": ausrichtung, "bewegung": "einblenden", "verzoegerung": 300, "dauer": 250}, **mehr)


def flaeche(name, x, y, b, h, farbe, **mehr):
    return dict({"art": "flaeche", "name": name, "x": x, "y": y, "b": b, "h": h, "farbe": farbe, "bewegung": "wischen", "richtung": "links",
                 "verzoegerung": 150, "dauer": 300}, **mehr)


# Podest und Startnummern zeichnet das Programm; ihren Kopf lässt es weg, weil das Layout {titel} oder {turnier} selbst zeigt.
BAUSTEIN = {"art": "baustein", "x": 0, "y": 0, "b": 1920, "h": 1080, "bewegung": "keine"}


def kopftexte(oben, unten, farbe, land, **schrift):
    """Kopf der ganzen Bilder: Überschrift mittig, darunter links die Unterzeile und rechts Ort und Land."""
    schmal = {"schrift": EXTRA, "fett": False}
    return [text("Überschrift", 480, 140, 960, 60, oben, 50, farbe, "mitte", **schmal), text("Unterzeile", 429, 208, 740, 50, unten, 38, "#ffffff", **schmal),
            text("Ort", 1220, 210, 190, 46, "{ort}", 34, "#ffffff", "mitte", **schrift), text("Land", 1450, 210, 130, 46, "{ortNation}", 34, land, "mitte", **schrift)]


def startkopf(land):
    """Kopf über den Startnummern: Turnier, darunter Disziplin und Runde, rechts Ort und Land. Schrift wie in TopTurnier Video."""
    schmal = {"schrift": EXTRA, "fett": True}
    return [text("Turnier", 480, 140, 960, 60, "{turnier}", 48, NAME, "mitte", **schmal), text("Disziplin und Runde", 429, 206, 660, 50, "{disziplinRunde}", 44, "#ffffff", **schmal),
            text("Ort", 1224, 206, 190, 50, "{ort}", 42, "#ffffff", "mitte", **schmal), text("Land", 1456, 204, 130, 50, "{ortNation}", 44, land, "mitte", schrift="Barlow Semi Condensed", fett=True)]


def ortsreiter(mitLand=True):
    """Reiter mit Ort und, wenn bekannt, Land unter dem Balken des DTV, in den Farben des Satzes, doppelt so groß wie im Raster."""
    k, b, h = 8, 892, 96
    bild = Image.new("RGBA", (b * k // 2, h * k // 2))
    stift = ImageDraw.Draw(bild)

    def rund(ecke, von, nach, weit=18):
        """Eckpunkt als Bogen (Bézier) zwischen den beiden Kanten."""
        a, b = ((ecke[0] + (z[0] - ecke[0]) * weit / np.hypot(z[0] - ecke[0], z[1] - ecke[1]),
                 ecke[1] + (z[1] - ecke[1]) * weit / np.hypot(z[0] - ecke[0], z[1] - ecke[1])) for z in (von, nach))
        return [tuple((1 - t) ** 2 * a[n] + 2 * t * (1 - t) * ecke[n] + t * t * b[n] for n in (0, 1)) for t in np.linspace(0, 1, 16)]

    def feld(links, rechts, farbe, rundLinks, rundRechts):
        """Schräges Feld mit goldenem Rand, im Raster ab 0."""
        for rand, f in ((0, "#a08a46"), (2, farbe)):
            o, u = rand, 47 - rand
            schraeg = lambda x, y: (x + 47 - y, y)  # 45 Grad
            l, r = links + rand * 1.4, rechts - 47 - rand * 1.4
            lo, ro, ru, lu = schraeg(l, o), schraeg(r, o), schraeg(r, u), schraeg(l, u)
            ecken = [lo] + (rund(ro, lo, ru) if rundRechts else [ro]) + [ru] + (rund(lu, ru, lo) if rundLinks else [lu])
            stift.polygon([(x * k, y * k) for x, y in ecken], fill=f)

    if mitLand:
        feld(258, 453, "#cccccc", False, True)
    feld(-7, 303, "#7a0b0b", True, not mitLand)
    return bild.resize((b, h), Image.LANCZOS)


def tanzpaar(ordner):
    """Das farbige Zeichen des DTV: Umriss aus dem Reiter „dance“, Farben aus dem Hintergrund, wo es frei steht."""
    a = np.array(Image.open(ordner / "dance.png").convert("RGBA")).astype(float)[22:146, 112:282]
    deckt = np.clip((a[..., 2] - 11) / (204 - 11), 0, 1)
    deckt[a[..., 0] - a[..., 2] > 112] = 0  # der rote Grund
    y, x = np.indices(deckt.shape)
    deckt[x + y > 278] = 0  # der goldene Rand unten rechts
    ys, xs = np.where(deckt > .5)
    umriss = Image.fromarray((deckt * 255).astype("uint8")).crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    bunt = Image.open(ordner / "background.jpg").convert("RGB").crop(PAAR)
    bild = bunt.resize(umriss.size, Image.LANCZOS).convert("RGBA")
    bild.putalpha(umriss)
    return bild


def grau(bild, balken, flaeche=None):
    """Das Feld links ohne Farbe, für Zeilen ohne Platz: aus der Grafik des Satzes, auf das Vieleck `flaeche` beschränkt."""
    b = bild.liste[balken]
    name = Path(b["datei"]).stem + "-grau.png"

    def male():
        farbig = Image.open(bild.ziel / b["datei"]).convert("RGBA")
        ohne = farbig.convert("LA").convert("RGBA")
        if not flaeche:
            return ohne
        maske = Image.new("L", farbig.size)
        ImageDraw.Draw(maske).polygon(flaeche, fill=255)
        leer = Image.new("RGBA", farbig.size)
        leer.paste(ohne, mask=maske)
        return leer.crop((0, 0, max(x for x, _ in flaeche), farbig.height))

    bild.gezeichnet(name, male)
    return name


# Nummernfeld links in den Balken der WDSF, bis zum Rand des großen Felds.
WDSF_NUMMERNFELD = [(0, 0), (103, 0), (102, 5), (94, 12), (88, 25), (84, 40), (84, 67), (0, 67)]


def darueber(x, y, b, farbe, textfarbe, **mehr):
    """Turnier und Runde (Siegerehrung: „Sieger · Turnier“) in einem Streifen auf dem Balken, so breit wie der Text."""
    return [nur(flaeche("Zeile darüber, Feld", x, y, b, 46, farbe, mindestbreite=160), "oberzeile"),
            nur(text("Zeile darüber", x + 22, y + 1, b - 44, 44, "{oberzeile}", 32, textfarbe, **mehr) | {"kleinste": 22}, "oberzeile")]


PAAR = (1775, 437, 1913, 537)  # das Zeichen im Hintergrund


def nur(element, feld):
    return dict(element, nur="gefuellt", nurFeld=feld)


def wenn(feld, elemente):
    """Dieselben Elemente, aber nur, wenn zusätzlich `feld` gilt."""
    return [nur(e, ",".join(filter(None, (feld, e.get("nurFeld"))))) for e in elemente]


def zeile(element):
    return dict(element, jeZeile=True)


def schreibe(ordner, kennung, name, stil, einblendungen, bilder):
    o = {"art": "tanzturnier-videovorlage", "format": 1, "kennung": kennung, "name": name, "stil": stil, "einblendungen": einblendungen,
         "bilder": bilder.eintraege(), "schriften": SCHRIFTEN}
    (HIER / ordner / "vorlage.json").write_text(json.dumps(o, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


NAME = "#4a0c28"


def wdsf(quelle, ordner, name, f):
    bild = Bilder(quelle and quelle / ordner, HIER / ordner)
    schmal = {"schrift": EXTRA, "fett": False}
    TEXT = 604  # Name und Zeile darunter stehen in jeder Bauchbinde hier, auch ohne Startnummer davor
    paar = lambda x, y, b: text("Name", x, y, b, 60, "{titel}", 42, NAME)
    unter = lambda b, inhalt="{untertitel}": text("Unterzeile", TEXT, 910, b, 52, inhalt, 40, "#ffffff", **schmal)
    nummer = lambda y: text("Startnummer", 451, y, 88, 66, "{startnummer}", 42, f["kreis"], "mitte")
    nation = text("Nation", 1424, 910, 118, 52, "{nation}", 40, f["nation"], "mitte")
    ohne, mit = "Free Text Lower NO tab.png", "Free Text Lower 2.png"

    def frei(*davor):  # rechts neben der Hauptzeile steht das Zeichen der WDSF
        return {"elemente": [bild(ohne), *davor, text("Hauptzeile", TEXT, 848, 900, 60, "{titel}", 42, NAME), unter(960)]}

    def mitKugel(inhalt, *streifen, **mehr):
        return {"elemente": darueber(210, 796, 1470, *streifen, **mehr) + [bild("Couples Lower + text.png"), inhalt, paar(TEXT, 848, 1040), unter(780, "{untertitelOhneLand}"), nation]}

    offizielle = {"elemente": [nur(bild(mit), "nation"), nur(bild(ohne), "!nation"), nur(text("Hauptzeile", TEXT, 848, 1040, 60, "{titel}", 42, NAME), "nation"),
                               nur(text("Hauptzeile ohne Nation", TEXT, 848, 900, 60, "{titel}", 42, NAME), "!nation"),
                               unter(780, "{untertitelOhneLand}"), nur(nation, "nation")]}

    def liste(balken, spalten):
        feld = bild(balken)
        ohnePlatz = nur(bild(grau(bild, balken, WDSF_NUMMERNFELD), feld["x"], feld["y"]), "platz,platzangabe")
        return {"zeileDy": 72.4, "zeilentakt": 60, "elemente": [bild("Standings Background.png", bewegung="einblenden")] + kopf()
                + [zeile(e) for e in [feld, ohnePlatz] + spalten]}

    # Flagge und Name bis `rechts`; hat keine Zeile der Liste eine Flagge, rückt der Name an ihre Stelle. Steht rechts daneben der Platz in Worten („Platz 31–48“, „ohne Platz“), endet er davor.
    def namen(x, rechts):
        name = lambda art, x, bis: text(art, x, y, bis - x, 56, "{mitte}", 36, NAME)
        return [nur({"art": "flagge", "name": "Flagge", "x": x, "y": y + 8, "b": 62, "h": 40, "bewegung": "einblenden", "verzoegerung": 300, "dauer": 250}, "flaggen"),
                nur(name("Name", x + 78, rechts), "flaggen,!platzangabe"), nur(name("Name ohne Flaggen", x, rechts), "!flaggen,!platzangabe"),
                nur(name("Name neben dem Platz", x + 78, rechts - 270), "flaggen,platzangabe"),
                nur(name("Name ohne Flaggen neben dem Platz", x, rechts - 270), "!flaggen,platzangabe"),
                nur(text("Platz in Worten", rechts - 250, y, 250, 56, "{platzangabe}", 32, NAME, "rechts", fett=False), "platzangabe")]

    def kopf():
        return [bild("Starting List Title Bar.png")] + kopftexte("{titel}", "{untertitel}", NAME, f["land"], fett=False)

    y = 315
    platz = text("Platz", 210, y, 72, 56, "{platz}", 34, f["platz"], "mitte")
    mitPunkten = liste("Standings Bar.png", [
        platz, text("Startnummer", 288, y, 80, 56, "{startnummer}", 34, f["nummer"], "mitte"), *namen(396, 1372),
        text("Nation", 1384, y, 100, 56, "{nation}", 36, "#000000", "rechts", fett=False), text("Punkte", 1550, y, 126, 56, "{gesamt}", 34, f["wert"], "mitte")])
    rechts = text("Nation", 1546, y, 126, 56, "{nation}", 38, f["wert"], "mitte", fett=False)
    ohnePunkte = liste("Starting List Bar.png", [platz, *namen(340, 1510), rechts])
    starter = liste("Starting List Bar.png", [text("Startnummer", 210, y, 72, 56, "{links}", 34, f["platz"], "mitte"),
                                              *namen(340, 1510), rechts])
    # Zwischenstand nach dem Skatingsystem: noch keine Plätze, also der Balken mit nur einem Feld links, darin die Startnummer.
    ohnePlaetze = liste("Starting List Bar.png", [text("Startnummer", 210, y, 72, 56, "{startnummer}", 34, f["platz"], "mitte"), *namen(340, 1372),
        text("Nation", 1384, y, 126, 56, "{nation}", 36, NAME, "rechts", fett=False), text("Punkte", 1546, y, 126, 56, "{gesamt}", 34, f["wert"], "mitte")])
    jeZeile = lambda l: [e for e in l["elemente"] if e.get("jeZeile")]

    def entweder(feld, ja, nein):
        return dict(ja, elemente=[e for e in ja["elemente"] if not e.get("jeZeile")] + wenn(feld, jeZeile(ja)) + wenn("!" + feld, jeZeile(nein)))

    zwischenstand = entweder("plaetze", mitPunkten, ohnePlaetze)
    # Ergebnis nach Tanz: mit absoluter Wertung wie der Zwischenstand, sonst ohne Kästchen für Punkte.
    tanzpunkte = entweder("spalte1", mitPunkten, ohnePunkte)
    felder = []
    for i, (x, xw) in enumerate(((294, 376), (514, 614), (752, 834), (972, 1053))):
        felder += [text(f"Kategorie {i + 1}", x, 924, xw - x, 58, "{komponente%d}" % (i + 1), 38, f["tab"]),
                   text(f"Punkte {i + 1}", xw, 924, 128, 58, "{punkte%d}" % (i + 1), 36, f["zahl"])]
    kiss = {"zeileDx": 150, "zeileDy": 0, "zeilentakt": 0, "elemente": [
        bild("Kiss & Cry.png"), *([flaeche("Punkte, Feld", 268, 926, 922, 52, f["punktefeld"], radius=12), flaeche("Gesamt, Feld", 1216, 930, 398, 50, f["punktefeld"], radius=12)] if f["punktefeld"] else []),
        nummer(828), paar(TEXT, 804, 786),
        text("Tanz und Verein", TEXT, 868, 686, 46, "{tanz} · {untertitel}", 32, "#ffffff", **schmal),
        nur(text("Abzug", 1300, 868, 340, 46, "{abzugWort} {abzug}", 32, "#ffffff", "rechts", **schmal), "abzug"),
        nur(text("Platz, Wort", 1452, 806, 118, 56, "{platzWort}", 32, NAME, "links", versalien=True), "platzWort"),
        text("Platz", 1572, 804, 84, 60, "{platz}", 42, NAME, "mitte"),
        nur(text("Gesamt, Wort", 1244, 930, 160, 56, "{gesamtWort}", 32, f["gesamt"], "links", versalien=True), "gesamtWort"),
        text("Gesamt", 1410, 926, 190, 60, "{gesamt}", 44, "#ffffff", "rechts"), *felder,
        # Offene Plätze einer Formation statt Punkten: je Wertungsrichter ein Feld, dann der Platz.
        zeile(nur(text("Wertungsrichter", 276, 924, 60, 58, "{links}", 36, f["tab"], "rechts"), "links,!platzWort")),
        zeile(nur(text("Platz des Wertungsrichters", 344, 924, 70, 58, "{rechts}", 36, f["zahl"]), "links,!platzWort")),
        zeile(nur(text("Platz der Formation", 276, 924, 140, 58, "{mitte} {rechts}", 36, f["zahl"], "mitte"), "!links,!platzWort"))]}
    tafel = {"elemente": [bild("Locator.png"), *([flaeche("Tanz, Feld", 326, 102, 316, 62, f["punktefeld"], radius=8)] if f["tafel"] == "#ffffff" else []),
                          text("Tanz", 336, 103, 296, 36, "{titel}", 34, f["tafel"], "mitte", **schmal),
                          text("Runde", 330, 137, 308, 27, "{rundeTanz}", 25, f["tafel"], "mitte", **schmal)]}
    einblendungen = {
        "paar": mitKugel(nummer(872), f["von"], "#ffffff", fett=False),
        "siegerehrung": mitKugel(text("Platz", 451, 872, 88, 66, "{kennung}", 42, f["kreis"], "mitte", kleinste=20), "@platz", "@platztext"),
        "offizielle": offizielle, "tanz": tafel, "infotext": frei(),
        "naechstes": frei(text("Uhrzeit", 464, 848, 130, 60, "{kennung}", 42, NAME)),
        "ergebnis": ohnePunkte, "ausgeschiedene": starter, "qualifizierte": starter, "einteilung": starter, "wertungsgericht": starter,
        "wertung": mitPunkten, "zwischenstand": zwischenstand, "tanzpunkte": tanzpunkte, "podest": {"elemente": kopf() + [BAUSTEIN]}, "kissandcry": kiss,
        "startnummern": {"elemente": [bild("Starting List Title Bar.png")] + startkopf(f["land"]) + [BAUSTEIN]},
        "randtafel": tafel}
    stil = {"balkenVon": f["von"], "balkenBis": f["bis"], "akzent": "#e8b020", "text": "#ffffff", "silber": "#c8ced6", "bronze": "#cd8950",
            "schrift": "", "logo": "", "logoplatte": "#ffffff"}
    schreibe(ordner, "satz:" + ordner, name, stil, einblendungen, bild)


def dtv(quelle):
    bild = Bilder(quelle and quelle / "dtv", HIER / "dtv")
    ROT, WEISS = "#7a0b0b", "#ffffff"
    s = {"schrift": SEMI, "fett": False}
    haupt = bild("mainbar.png", 207, 836, .5)
    TEXT = 420  # Hauptzeile und Zeile darunter beginnen in jeder Bauchbinde und auf den Tafeln hier
    zeilen = [text("Hauptzeile", TEXT, 842, 1660 - TEXT, 60, "{titel}", 46, ROT, **s), text("Unterzeile", TEXT, 904, 1040 - TEXT, 52, "{untertitel}", 34, WEISS, **s)]

    def kopf():
        return [bild("mainbar.png", 207, 118, .5), text("Überschrift", TEXT, 124, 1660 - TEXT, 60, "{titel}", 46, ROT, **s),
                text("Unterzeile", TEXT, 186, 1100 - TEXT, 52, "{untertitel}", 32, WEISS, **s)]

    def mitErklaerung(layout):
        """Unterzeile mit der Zählweise: Unter 24 kürzt das Programm die Erklärung, statt sie noch kleiner zu setzen."""
        return dict(layout, elemente=[e | {"kleinste": 24} if e["name"] == "Unterzeile" else e for e in layout["elemente"]])

    def startbild():
        bild.gezeichnet("ort.png", ortsreiter)
        bild.gezeichnet("ort-ohne-land.png", lambda: ortsreiter(False))
        bild.gezeichnet("tanzpaar.png", lambda: tanzpaar(HIER / "dtv"))
        b = bild.liste["tanzpaar.png"]["groesse"]
        return [bild("mainbar.png", 193, 133, .5), nur(bild("ort.png", 1178, 206, .5), "ort,ortNation"), nur(bild("ort-ohne-land.png", 1178, 206, .5), "ort,!ortNation"), bild("tanzpaar.png", 1505, 150, 64 / b[0])] \
            + startkopf("#1c1c1c")

    def liste(balken, ecke, spalten):
        feld = bild(ecke, 205, 312, .5)
        ohnePlatz = nur(bild(grau(bild, ecke), feld["x"], feld["y"], .5), "platz,platzangabe")
        return {"zeileDy": 72.4, "zeilentakt": 60, "elemente": [bild("background.jpg", bewegung="einblenden")] + kopf()
            + [zeile(e) for e in [bild(balken, 205, 312, .5), feld, ohnePlatz] + spalten]}

    links = lambda inhalt: text("Platz oder Nummer", 208, 316, 82, 52, inhalt, 38, WEISS, "mitte", **s)
    verein = text("Verein", 1080, 316, 440, 52, "{rechts}", 28, "#333333", "rechts", **s)
    kaestchen = text("Nation", 1566, 316, 96, 52, "{nation}", 32, "#333333", "mitte", **s)  # Landesverbände haben kein Kürzel, dann bleibt es leer
    # Rechts außen der Platz in Worten („Platz 31–48“, „ohne Platz“), Name und Verein sind dann schmaler. Steht er in
    # Zeilen ohne Zahlen schon anstelle des Vereins, bleibt es dabei.
    neben = "platzangabe,rechtsUnten"
    vereinNeben = text("Verein neben dem Platz", 1000, 316, 330, 52, "{rechts}", 28, "#333333", "rechts", **s)
    platzangabe = text("Platz in Worten", 1340, 316, 180, 52, "{platzangabe}", 32, ROT, "rechts", **s)

    def namen(x, bis, zusatz=""):
        """Flagge direkt vor dem Namen; hat keine Zeile der Liste eine Flagge, rückt der Name an ihre Stelle."""
        name = lambda art, x, bis: text(art + zusatz, x, 316, bis - x, 52, "{mitte}", 38, ROT, **s)
        return [nur({"art": "flagge", "name": "Flagge" + zusatz, "x": x, "y": 322, "b": 62, "h": 40, "bewegung": "einblenden", "verzoegerung": 300, "dauer": 250}, "flaggen"),
                nur(name("Name", x + 74, bis), "flaggen"), nur(name("Name ohne Flaggen", x, bis), "!flaggen")]

    def namenNeben(x):  # die Flagge kommt aus `namen`
        return [e for e in wenn("platzangabe", namen(x, 980, " neben dem Platz")) if e["art"] != "flagge"]

    def namenJe(x):
        return [e if e["art"] == "flagge" else wenn("!platzangabe", [e])[0] for e in namen(x, 1070)] + namenNeben(x)

    vereine = [nur(verein, "!platzangabe"), nur(vereinNeben, neben), nur(platzangabe, neben)]
    starter = liste("qualifiedbar2.png", "qualifiedbar3.png", [links("{links}"), *namenJe(326), *vereine, kaestchen])
    ergebnis = liste("resultbar2.png", "resultbar3.png", [
        links("{platz}"), text("Startnummer", 304, 316, 84, 52, "{startnummer}", 32, "#333333", "mitte", **s), *namenJe(394), *vereine, kaestchen])
    # Zahlen in Spalten, die Summe im Kästchen rechts. Zeilen ohne Zahlen („ohne Platz“) sehen aus wie im Ergebnis.
    spalten = {"spaltenbreite": 104, "kleinste": 18}
    tabelle = liste("resultbar2.png", "resultbar3.png", [
        nur(flaeche("Hervorgehoben", 318, 364, 1367, 5, "#c0a256", verzoegerung=450), "hervor"), links("{links}"),
        nur(text("Startnummer", 304, 316, 84, 52, "{startnummer}", 32, "#333333", "mitte", **s), "platz"),
        *wenn("!wert1", [*namenJe(394), *vereine, nur(verein, "platzangabe,!rechtsUnten"), kaestchen]), *wenn("wert1", namen(394, 1668, " neben den Zahlen")),
        nur(text("Zahlen", 820, 316, 865, 52, "{werte}", 34, "#333333", "rechts", **s, **spalten), "wert1")])
    tabelle["elemente"] += [
        nur(flaeche("Spaltenköpfe, Feld", 281, 270, 1404, 38, ROT), "spalte1"),
        nur(text("Spaltenköpfe", 820, 270, 865, 38, "{spalten}", 26, WEISS, "rechts", **s, **spalten), "spalte1"),
        nur(flaeche("Legende, Feld", 281, 312, 1404, 40, ROT, nachZeilen=True), "legende"),
        nur(text("Legende", 304, 312, 1358, 40, "{legende}", 26, WEISS, nachZeilen=True, **s), "legende")]
    tafel = {"elemente": [bild("dance.png", 96, 64, .5), text("Tanz", 290, 70, 330, 46, "{titel}", 36, ROT, "mitte", **s),
                          text("Runde", 276, 112, 316, 34, "{rundeTanz}", 24, "#333333", "mitte", **s)]}
    frei = {"elemente": [haupt, *zeilen]}
    kugel = lambda name: {"elemente": [haupt, bild("startnr.png", 296, 850, .5), text(name, 300, 866, 88, 66, "{kennung}", 44, ROT, "mitte", **s) | {"kleinste": 20}, *zeilen]}
    einblendungen = {
        "paar": {"elemente": darueber(420, 796, 1270, ROT, WEISS, **s) + kugel("Startnummer")["elemente"]},
        "siegerehrung": {"elemente": darueber(420, 796, 1270, "@platz", "@platztext", **s) + kugel("Platz")["elemente"]},
        "offizielle": frei, "tanz": tafel, "infotext": frei,
        "naechstes": kugel("Uhrzeit"), "ergebnis": ergebnis, "qualifizierte": starter, "ausgeschiedene": starter, "einteilung": starter, "wertungsgericht": starter,
        "wertung": mitErklaerung(tabelle), "zwischenstand": tabelle, "tanzpunkte": tabelle, "podest": {"elemente": kopf() + [BAUSTEIN]}, "randtafel": tafel,
        "startnummern": {"elemente": startbild() + [BAUSTEIN]}}
    stil = {"balkenVon": ROT, "balkenBis": "#a01818", "akzent": "#c0a256", "text": WEISS, "silber": "#c8ced6", "bronze": "#cd8950",
            "schrift": SEMI, "logo": "", "logoplatte": "#ffffff"}
    schreibe("dtv", "satz:dtv", "DTV", stil, einblendungen, bild)


BLAU = {"von": "#0a2f7c", "bis": "#1468b8", "gesamt": "#ffffff", "tafel": "#ffffff", "zahl": "#ffffff", "wert": "#ffffff", "nummer": "#ffffff",
        "punktefeld": "#0a2f7c"}  # dunkle Fläche hinter Kürzeln und Punkten im Kiss and Cry; leer = die Grafik ist kräftig genug
if __name__ == "__main__":
    q = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    wdsf(q, "wdsf-grandslam", "WDSF GrandSlam", BLAU | {"kreis": "#ffffff", "platz": "#000000", "nation": "#18c4f0", "land": "#18c4f0", "tab": "#30d0f4"})
    wdsf(q, "wdsf-world-european", "WDSF World and European Championship", BLAU | {"kreis": "#000000", "platz": "#000000", "nation": "#ff7a30", "land": "#000000", "tab": "#ffc83c"})
    wdsf(q, "wdsf-open", "WDSF Open", BLAU | {"von": "#3c3c3c", "bis": "#6e6e6e", "kreis": "#000000", "platz": "#000000", "nation": "#ffffff", "land": "#000000", "tab": NAME, "zahl": "#000000", "punktefeld": "",
         "wert": "#000000", "nummer": "#000000", "gesamt": "#b0b0b0", "tafel": "#000000"})
    wdsf(q, "wdsf-pd", "WDSF Professional Division", BLAU | {"von": "#8c2c14", "bis": "#b85420", "kreis": "#ffffff", "platz": "#000000", "nation": "#ffc83c", "land": "#000000", "tab": "#ffd050",
         "tafel": "#000000", "punktefeld": "#6e2010"})
    dtv(q)

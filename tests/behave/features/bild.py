"""Messungen an fertigen Bildern, unabhängig vom Zeichencode des Programms."""
import numpy as np
from PIL import Image

KEY = np.array([255, 0, 255])


def lade(pfad):
    with Image.open(pfad) as b:
        return np.asarray(b.convert("RGBA")).astype(int)


def deckend(b):
    return b[:, :, 3] > 0


def rahmen(maske):
    """Links, oben, rechts, unten der belegten Fläche."""
    y, x = np.where(maske)
    assert len(x), "Das Bild ist leer."
    return x.min(), y.min(), x.max() + 1, y.max() + 1


def halbdeckend(b):
    a = b[:, :, 3]
    return int(((a > 0) & (a < 255)).sum())


def mischpunkte(b):
    """Bildpunkte, die halb Key-Farbe, halb Grafik sind."""
    rgb = b[:, :, :3]
    kein_key = (rgb != KEY).any(axis=2)
    return int((kein_key & (np.minimum(rgb[:, :, 0], rgb[:, :, 2]) - rgb[:, :, 1] > 25)).sum())


def helligkeit(farbe):
    c = np.asarray(farbe, dtype=float) / 255
    c = np.where(c <= 0.03928, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    return c @ np.array([0.2126, 0.7152, 0.0722])


def kontrast(a, b):
    a, b = helligkeit(a), helligkeit(b)
    return (max(a, b) + 0.05) / (min(a, b) + 0.05)


def farben(b, maske=None):
    """Farben nach Häufigkeit: [(Anteil, (r, g, b))]."""
    m = deckend(b) if maske is None else maske & deckend(b)
    werte, zahl = np.unique(b[m][:, :3], axis=0, return_counts=True)
    folge = np.argsort(-zahl)
    return [(zahl[i] / zahl.sum(), tuple(int(x) for x in werte[i])) for i in folge]


def feld(b, zeile):
    """Das farbige Feld ganz links in einer Bildzeile: (links, rechts, Farbe)."""
    m = deckend(b)[zeile]
    links = int(np.argmax(m))
    farbe = b[zeile, links + 6, :3]
    x = links + 6
    while x < b.shape[1] and m[x] and np.abs(b[zeile, x, :3] - farbe).max() <= 12:
        x += 1
    return links, x, tuple(int(v) for v in farbe)


def abschnitte(maske1d, mindestens=1):
    """Zusammenhängende Stücke einer Wahrheitsreihe als (von, bis)."""
    aus, von = [], None
    for i, w in enumerate(list(maske1d) + [False]):
        if w and von is None:
            von = i
        elif not w and von is not None:
            if i - von >= mindestens:
                aus.append((von, i))
            von = None
    return aus


def schriftzeilen(b, x0, x1, schwelle=0.55):
    """Höhen der hellen Schriftzeilen im Streifen x0…x1."""
    teil = b[:, x0:x1]
    hell = (helligkeit(teil[:, :, :3]) > schwelle) & deckend(teil)
    return [(v, n) for v, n in abschnitte(hell.any(axis=1), 6)]

def umrisskontrast(b, grund=(222, 184, 135)):
    """Kontrast heller Schrift zu dem, was 3 bis 4 Bildpunkte neben ihr steht, über einem Kamerabild in `grund`."""
    a = b[:, :, 3:] / 255
    bild = b[:, :, :3] * a + np.array(grund) * (1 - a)
    schrift = helligkeit(bild) > 0.85

    def breiter(m, n):
        for _ in range(n):
            g = m.copy()
            g[1:] |= m[:-1]
            g[:-1] |= m[1:]
            g[:, 1:] |= m[:, :-1]
            g[:, :-1] |= m[:, 1:]
            m = g
        return m
    ring = breiter(schrift, 4) & ~breiter(schrift, 2)
    assert schrift.sum() > 500, "Keine helle Schrift im Bild."
    neben = np.percentile(helligkeit(bild[ring]), 98)
    return (np.median(helligkeit(bild[schrift])) + 0.05) / (neben + 0.05)

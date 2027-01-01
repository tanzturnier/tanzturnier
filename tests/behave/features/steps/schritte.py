"""Schritte zu den Anforderungen an die Fernsehgrafik."""
import json
import os
import re
import subprocess
import time
import urllib.parse

import numpy as np
from behave import step

import bild as messe
from pruefstand import Pruefstand, programm, umgebung


def schritt(*texte):
    """Derselbe Schritt in mehreren Wortstellungen („Dann ist …“, „Und … ist“)."""
    def merke(f):
        for t in texte:
            step(t)(f)
        return f
    return merke


def gleich(ist, soll, was):
    assert ist == soll, "%s: erwartet „%s“, ist „%s“" % (was, soll, ist)


def stand(c):
    return c.stand.stand()


def vorschau(c):
    return stand(c)["vorschau"]


def blaettere_bis(c, feld, fertig):
    for um in (-99, 1):
        for _ in range(1 if um < 0 else 99):
            if fertig(stand(c)):
                return
            c.stand.tu("blaettere", feld, um=um)
    assert fertig(stand(c)), "%s lässt sich nicht so wählen" % feld


def alle_seiten(c):
    """Zeilen aller Seiten der gewählten Einblendung."""
    zeilen = list(vorschau(c)["zeilen"])
    for _ in range(vorschau(c)["seiten"] - 1):
        c.stand.tu("blaettere", "seite")
        zeilen += vorschau(c)["zeilen"]
    return zeilen


def zeichne(c, quelle="vorschau", **mehr):
    pfad = c.stand.datei()
    antwort = c.stand.tu("bild", quelle, datei=pfad, **mehr)
    assert antwort["ok"], "Das Bild wurde nicht geschrieben."
    return messe.lade(pfad), antwort["gekuerzt"]


def uebergang(c, von, nach, anteil=None, **mehr):
    if anteil is None:
        return c.stand.tu("uebergang", von=von, nach=nach)
    pfad = c.stand.datei()
    c.stand.tu("uebergang", von=von, nach=nach, anteil=anteil, datei=pfad, **mehr)
    return messe.lade(pfad)


def zahl(t):
    return float(t.replace(",", "."))


# --- Lage -----------------------------------------------------------------

@schritt("ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde")
def _(c):
    if c.stand is None:  # Szenarien ohne laufenden Prüfstand
        c.stand = Pruefstand(c.ordner)
    c.stand.basis = None
    if "zwei-bildschirme" in c.scenario.effective_tags:
        c.stand.beende()
        c.stand = c._root["stand"] = Pruefstand(c.ordner, schirme=2)
    neu(c)


def neu(c, **gestaltung):
    c.stand.basis = None
    c.stand.tu("neu", gestaltung=gestaltung)
    blaettere_bis(c, "runde", lambda s: s["wahl"]["runde"] == s["runden"] - 1)


@schritt("die Lage ist „{lage}“", "die Lage wird zu „{lage}“", "die Lage zu „{lage}“ wird")
def _(c, lage):
    c.stand.tu("lage", lage)


@schritt("es ist Runde {n:d} gewählt")
def _(c, n):
    blaettere_bis(c, "runde", lambda s: s["wahl"]["runde"] == n - 1)


@schritt("ist Runde {n:d} gewählt")
def _(c, n):
    gleich(stand(c)["wahl"]["runde"], n - 1, "Runde")


@schritt("es ist Startnummer {n:d} gewählt")
def _(c, n):
    blaettere_bis(c, "paar", lambda s: s["wahl"]["startnummer"] == n)


@schritt("ich alle Auftritte durchblättere")
def _(c):
    c.stand.tu("blaettere", "paar", um=-99)
    c.auftritte = []
    for _ in range(vorschau_zahl(c)):
        c.auftritte.append(vorschau(c))
        c.stand.tu("blaettere", "paar")


def vorschau_zahl(c):
    return int(vorschau(c)["oberzeile"].rsplit(" von ", 1)[1])


@schritt("heißen sie der Reihe nach „{wort} 1 von {n:d}“ bis „{wort2} {m:d} von {k:d}“")
def _(c, wort, n, wort2, m, k):
    gleich([a["oberzeile"].rsplit(" · ", 1)[1] for a in c.auftritte],
           ["%s %d von %d" % (wort, i + 1, n) for i in range(m)], "Auftritte")
    assert len({a["kennung"] for a in c.auftritte}) == n, "eine Startnummer kommt doppelt"


@schritt("die Startfolge nennt dieselbe Reihenfolge")
def _(c):
    c.stand.tu("waehle", "Einteilung")
    gleich([z["mitte"] for z in alle_seiten(c)], [a["titel"] for a in c.auftritte], "Startfolge")


@schritt("stehen in der Liste die Plätze „{t}“")
def _(c, t):
    gleich(", ".join(z["links"] for z in alle_seiten(c)), t, "Plätze")


@schritt("es ist Tanz {n:d} gewählt")
def _(c, n):
    blaettere_bis(c, "tanz", lambda s: s["wahl"]["tanz"] == n - 1)


@schritt("ist Tanz {n:d} gewählt")
def _(c, n):
    gleich(stand(c)["wahl"]["tanz"], n - 1, "Tanz")


@schritt("ist Gruppe {n:d} gewählt")
def _(c, n):
    gleich(stand(c)["wahl"]["gruppe"], n - 1, "Gruppe")


@schritt("ist Seite {n:d} gewählt")
def _(c, n):
    gleich(stand(c)["wahl"]["seite"], n - 1, "Seite")


@schritt("es ist das {n:d}. Paar der Endrunde gewählt")
def _(c, n):
    nr = stand(c)["endrundenfeld"][n - 1]
    blaettere_bis(c, "paar", lambda s: s["wahl"]["startnummer"] == nr)


@schritt("die Pause endet in {n:d} Sekunden mit „{mit}“")
def _(c, n, mit):
    from datetime import datetime, timedelta
    c.stand.tu("pause", (datetime.now() + timedelta(seconds=n)).strftime("%H:%M:%S"), mit=mit)


@schritt("der Infotext ist „{text}“")
def _(c, text):
    c.stand.tu("infotext", text)


@schritt("Bauchbinden blenden nach {n:d} Sekunde aus")
def _(c, n):
    c.stand.tu("autoaus", sekunden=n)


@schritt("das Turnier läuft mit der Balkenfarbe „{farbe}“")
def _(c, farbe):
    neu(c, balkenVon=farbe)


@schritt("das Turnier läuft ohne Animationen")
def _(c):
    neu(c, bewegung=False)


@schritt("das Ergebnis ist im Steuerfenster freigegeben")
def _(c):
    c.stand.tu("freigabe", an=True)


@schritt("die Ausgabe läuft", "ich die Ausgabe starte")
def _(c):
    c.stand.tu("ausgabe", an=True)
    assert stand(c)["ausgabe"], "Die Ausgabe läuft nicht."


@schritt("die Ausgabe läuft als Vollbild")
def _(c):
    c.stand.tu("bildschirm", "letzter")
    c.stand.tu("ausgabe", an=True)


# --- Bedienung ------------------------------------------------------------

@schritt("ich „{was}“ in die Vorschau lege")
def _(c, was):
    c.stand.tu("waehle", was)


@schritt("ich „{was}“ sende")
def _(c, was):
    c.stand.tu("waehle", was)
    assert c.stand.tu("sende")["ok"], "„%s“ ging nicht auf Sendung: %s" % (was, vorschau(c)["hinweis"])


@schritt("ich sende")
def _(c):
    assert c.stand.tu("sende")["ok"], "ging nicht auf Sendung"


@schritt("ich sende und die Rückfrage {wie}")
def _(c, wie):
    vorher = stand(c)["fragen"]
    c.stand.tu("sende", antwort=ja(wie))
    gleich(stand(c)["fragen"], vorher + 1, "Zahl der Rückfragen")


def ja(wie):
    return {"bestätige": "ja", "ablehne": "nein"}[wie]


@schritt("sie lässt sich nicht senden")
def _(c):
    assert not c.stand.tu("sende")["ok"], "ging trotz Sperre hinaus"
    gleich(stand(c)["sendung"]["form"], "leer", "Sendung")


@schritt("ich ausblende")
def _(c):
    c.stand.tu("ausblenden")


@schritt("ich eine Seite weiterblättere")
def _(c):
    vorher = stand(c)["wahl"]["seite"]
    c.stand.tu("blaettere", "seite")
    gleich(stand(c)["wahl"]["seite"], vorher + 1, "Seite")


@schritt("ich eine Gruppe weiterblättere")
def _(c):
    c.stand.tu("blaettere", "gruppe")
    gleich(stand(c)["wahl"]["gruppe"], 1, "Gruppe")


@schritt("ich einen Tanz weiterblättere")
def _(c):
    c.stand.tu("blaettere", "tanz")


@schritt("ich ein Paar weiterblättere")
def _(c):
    c.stand.tu("blaettere", "paar")


@schritt("ich neben „{feld}“ auf ▶ klicke")
def _(c, feld):
    c.stand.tu("pfeil", feld)


@schritt("ich neben „{feld}“ auf ▶ klicke und die Rückfrage {wie}")
def _(c, feld, wie):
    vorher = stand(c)["fragen"]
    c.stand.tu("pfeil", feld, antwort=ja(wie))
    gleich(stand(c)["fragen"], vorher + 1, "Zahl der Rückfragen")


@schritt("die Sendung ist eine andere als vorher")
def _(c):
    neu = stand(c)["sendung"]
    assert neu["form"] != "Leer" and neu != c.vorher, "Sendung unverändert"


@schritt("steht Seite {n:d} auf Sendung")
def _(c, n):
    s = stand(c)
    assert s["sendung"]["form"] != "Leer", "Sendung leer"
    gleich(s["sendewahl"]["seite"] + 1, n, "Seite auf Sendung")


@schritt("ist das {n:d}. Paar der Endrunde auf dem Sendebild")
def _(c, n):
    s = stand(c)
    gleich(s["sendewahl"]["startnummer"], s["endrundenfeld"][n - 1], "Startnummer auf Sendung")


@schritt("ich mir die Sendung merke")
def _(c):
    c.vorher = stand(c)["sendung"]


@schritt("ist die Sendung dieselbe wie vorher")
def _(c):
    gleich(stand(c)["sendung"], c.vorher, "Sendung")


@schritt("ich eine Runde weiterblättere")
def _(c):
    c.stand.tu("blaettere", "runde")


@schritt("ich bis zu Platz 1 blättere")
def _(c):
    # Die Reihe läuft vom letzten zum ersten Platz.
    for _ in range(9):
        if vorschau(c)["rang"] == 1:
            break
        c.stand.tu("blaettere", "platz")


@schritt("ich bis zur letzten Seite blättere")
def _(c):
    alle_seiten(c)


@schritt("{n:d} ms vergehen")
def _(c, n):
    c.stand.tu("warte", ms=n)


@schritt("ich den Knopf „{knopf}“ drücke")
def _(c, knopf):
    c.stand.tu("knopf", knopf)


@schritt("ich den Knopf „{knopf}“ drücke und die Rückfrage {wie}")
def _(c, knopf, wie):
    vorher = stand(c)["fragen"]
    c.stand.tu("knopf", knopf, antwort=ja(wie))
    gleich(stand(c)["fragen"], vorher + 1, "Zahl der Rückfragen")


@schritt("ich das Ausgabefenster schließe und die Rückfrage {wie}")
def _(c, wie):
    vorher = stand(c)["fragen"]
    c.stand.tu("schliesse ausgabe", antwort=ja(wie))
    gleich(stand(c)["fragen"], vorher + 1, "Zahl der Rückfragen")


@schritt("ich die Taste {taste} drücke")
def _(c, taste):
    c.stand.tu("taste", taste)


@schritt("ich die Taste {taste} drücke und die Rückfrage {wie}")
def _(c, taste, wie):
    vorher = stand(c)["fragen"]
    c.stand.tu("taste", taste, antwort=ja(wie))
    gleich(stand(c)["fragen"], vorher + 1, "Zahl der Rückfragen")


@schritt("„{name}“ liegt auf der Taste {taste}")
def _(c, name, taste):
    c.stand.tu("belege", name, taste=taste)


@schritt("liegt auf der Taste {taste} nichts mehr")
def _(c, taste):
    assert "liegt nichts" in c.stand.roh("taste", taste).get("fehler", ""), "Taste %s ist noch belegt" % taste


@schritt("der Vorschau-Modus ist aus")
def _(c):
    c.stand.tu("vorschaumodus", an=False)


@schritt("ist das {n:d}. Paar der Endrunde auf Sendung")
def _(c, n):
    s = stand(c)
    gleich((s["sendewahl"]["bild"], s["sendewahl"]["startnummer"]), ("Paar", s["endrundenfeld"][n - 1]), "Sendung")


@schritt("das {n:d}. Paar der Endrunde ist nicht mehr auf Sendung")
def _(c, n):
    s = stand(c)
    assert s["sendewahl"]["startnummer"] != s["endrundenfeld"][n - 1], "steht noch auf Sendung"


@schritt("ist der Knopf „{knopf}“ gesperrt und nennt „{grund}“")
def _(c, knopf, grund):
    assert grund in stand(c)["gesperrt"].get(knopf, ""), stand(c)["gesperrt"]


@schritt("der Knopf „{knopf}“ ist gesperrt")
def _(c, knopf):
    assert knopf in stand(c)["gesperrt"], stand(c)["gesperrt"]


@schritt("der Knopf „{knopf}“ ist frei")
def _(c, knopf):
    assert knopf not in stand(c)["gesperrt"], stand(c)["gesperrt"][knopf]


@schritt("ich die Startnummer des {n:d}. Paars der Endrunde tippe")
def _(c, n):
    c.stand.tu("tippe", "%d\n" % stand(c)["endrundenfeld"][n - 1])


@schritt("ich die Tafel mit dem Tanz einschalte")
def _(c):
    c.stand.tu("merke", "vor der Tafel", quelle="ausgabe")
    c.stand.tu("tafel", an=True)


@schritt("ich das Mausrad über allen Feldern drehe")
def _(c):
    c.auswahl = stand(c)["wahl"]
    c.stand.tu("mausrad")


@schritt("der Bildschirm der Ausgabe verschwindet")
def _(c):
    c.stand.tu("bildschirm", "weg")


@schritt("der Bildschirm der Ausgabe wiederkommt")
def _(c):
    c.stand.tu("bildschirm", "da")


@schritt("vom Stream Deck „{befehl}“ kommt")
def _(c, befehl):
    c.status, c.antwort = c.stand.fern(befehl)


@schritt("vom Stream Deck „{befehl}“ mit falschem Schlüssel kommt")
def _(c, befehl):
    c.status, c.antwort = c.stand.fern(befehl, schluessel="falsch")


# --- Bedienseite im Browser ------------------------------------------------

def seite(c, befehl, **angaben):
    angaben["seite"] = 1
    c.status, c.antwort = c.stand.fern(befehl + ("&" if "?" in befehl else "?") + urllib.parse.urlencode(angaben))
    c.nummern_davor, c.gesehen = getattr(c, "gesehen", None), c.antwort


@schritt("von der Bedienseite „{befehl}“ kommt")
def _(c, befehl):
    seite(c, befehl)


@schritt("die Bedienseite darf Ergebnisse freigeben")
def _(c):
    c.stand.fernstart(freigabe=True)


@schritt("liefert die Fernsteuerung „{pfad}“ als „{art}“", "sie liefert „{pfad}“ als „{art}“")
def _(c, pfad, art):
    status, typ, inhalt = c.stand.fernroh(pfad)
    gleich(status, 200, "Status")
    assert typ.startswith(art) and inhalt, typ


@schritt("mit falschem Schlüssel liefert sie nichts davon")
def _(c):
    for pfad in ("bedienen", "bild/vorschau", "bild/sendung"):
        gleich(c.stand.fernroh(pfad, schluessel="falsch"), (403, "", b""), pfad)


@schritt("„{t}“ ist gewählt")
def _(c, t):
    gleich(stand(c)["wahl"]["bild"], t, "Auswahl")


@schritt("stehen die Einblendungen überall in diesen Gruppen")
def _(c):
    soll = [[z["Gruppe"], z["Einblendungen"].split(", ")] for z in c.table]
    c.ordnung = c.stand.tu("knopfordnung")
    gleich(c.ordnung["fenster"], soll, "Steuerfenster")
    gleich(c.ordnung["dialog"], soll, "Tastenkürzel-Dialog")
    seite(c, "status")
    bedienseite = []
    for _kennung, name, _grund, gruppe in c.antwort["bilder"]:
        if not bedienseite or bedienseite[-1][0] != gruppe:
            bedienseite.append([gruppe, []])
        bedienseite[-1][1].append(name)
    gleich(bedienseite, soll, "Bedienseite")


@schritt("auf 1280 × 720 ist kein Einblendungsknopf seitlich abgeschnitten")
def _(c):
    gleich((c.ordnung["breite"], c.ordnung["hoehe"]), (1280, 720), "Fenstergröße")
    gleich(c.ordnung["verdeckt"], [], "abgeschnittene Knöpfe")
    assert c.ordnung["dialoghoehe"] <= 680, "Tastenkürzel-Dialog %d hoch" % c.ordnung["dialoghoehe"]


@schritt("ist die Nummer der Vorschau gleich geblieben")
def _(c):
    gleich(c.gesehen["nummern"]["vorschau"], c.nummern_davor["nummern"]["vorschau"], "Nummer")


@schritt("ist die Nummer der Vorschau neu")
def _(c):
    assert c.gesehen["nummern"]["vorschau"] != c.nummern_davor["nummern"]["vorschau"]


@schritt("jemand am Steuerfenster „{t}“ in die Vorschau legt")
def _(c, t):
    c.stand.tu("waehle", t)


@schritt("die Bedienseite das Gesehene sendet")
def _(c):
    seite(c, "senden", nummer=c.gesehen["nummern"]["vorschau"])


@schritt("die Bedienseite die Rückfrage bejaht")
def _(c):
    seite(c, "freigeben", marke=c.gesehen["rueckfrage"]["marke"])


@schritt("fragt die Bedienseite nach der Freigabe, bietet sie aber nicht an")
def _(c):
    assert c.gesehen["rueckfrage"]["text"], c.gesehen
    gleich(c.gesehen["rueckfrage"]["marke"], "", "Marke")


@schritt("die Bedienseite in der Liste „{feld}“ den {n:d}. Eintrag wählt")
def _(c, feld, n):
    seite(c, "waehlen/" + feld, eintrag=n - 1)


@schritt("steht die Liste „{feld}“ auf dem {n:d}. Eintrag")
def _(c, feld, n):
    gleich(next(x for x in c.gesehen["listen"] if x["feld"] == feld)["gewaehlt"], n - 1, feld)


# --- Inhalt ---------------------------------------------------------------

@schritt("ist die Vorschau eine {form}", "die Vorschau ist eine {form}")
def _(c, form):
    s = vorschau(c)
    m = re.fullmatch(r"Tafel mit (\d+) (Startnummern|Paaren)", form)
    if m and m.group(2) == "Startnummern":
        gleich(s["form"], "nummern", "Form")
        gleich(len(s["nummern"]), int(m.group(1)), "Startnummern")
    elif form == "Nummerntafel":
        gleich(s["form"], "nummern", "Form")
    elif m:
        gleich(s["form"], "podest", "Form")
        gleich(len(s["zeilen"]), int(m.group(1)), "Paare")
        assert all(z["mitte"] for z in s["zeilen"])
    else:
        assert s["form"] == form.lower(), "erwartet %s, ist %s (%s)" % (form, s["form"], s["hinweis"])


@schritt("die Einteilung zeigt Namen")
def _(c):
    c.stand.tu("einteilungnamen", an=True)


@schritt("danach kommt „{titel}“ mit den Startnummern dieser Gruppe")
def _(c, titel):
    s = vorschau(c)
    gleich(s["danachTitel"], titel, "nächste Gruppe")
    assert s["danach"] and all(n.isdigit() for n in s["danach"]), s["danach"]
    gleich("Gruppe 1 / 1" in titel, sorted(s["danach"]) == sorted(s["nummern"]), "dieselben Paare")


@schritt("danach kommt nichts")
def _(c):
    gleich((vorschau(c)["danachTitel"], vorschau(c)["danach"]), ("", []), "nächste Gruppe")


@schritt("der Hinweis enthält „{t}“")
def _(c, t):
    assert t in vorschau(c)["hinweis"], vorschau(c)["hinweis"]


@schritt("ist die Vorschau leer")
def _(c):
    gleich(vorschau(c)["form"], "leer", "Vorschau")


@schritt("die Vorschau nennt einen Grund")
def _(c):
    assert vorschau(c)["hinweis"], "kein Hinweis"


@schritt("hat die Vorschau {n:d} Seiten")
def _(c, n):
    gleich(vorschau(c)["seiten"], n, "Seiten")


@schritt("der Titel lautet „{t}“", "lautet der Titel „{t}“")
def _(c, t):
    gleich(vorschau(c)["titel"], t, "Titel")


@schritt("der Titel enthält „{t}“", "enthält der Titel „{t}“")
def _(c, t):
    assert t in vorschau(c)["titel"], vorschau(c)["titel"]


@schritt("der Untertitel lautet „{t}“", "lautet der Untertitel „{t}“")
def _(c, t):
    gleich(vorschau(c)["untertitel"], t, "Untertitel")


@schritt("der Untertitel enthält „{t}“", "enthält der Untertitel „{t}“")
def _(c, t):
    assert t in vorschau(c)["untertitel"], vorschau(c)["untertitel"]


@schritt("der Untertitel ist nicht leer")
def _(c):
    assert vorschau(c)["untertitel"]


@schritt("die Zeile darüber lautet „{t}“")
def _(c, t):
    gleich(vorschau(c)["oberzeile"], t, "Oberzeile")


@schritt("die Zeile darüber enthält „{t}“")
def _(c, t):
    assert t in vorschau(c)["oberzeile"], vorschau(c)["oberzeile"]


@schritt("lautet die Kennung „{t}“")
def _(c, t):
    gleich(vorschau(c)["kennung"], t, "Kennung")


@schritt("die Kennung ist eine Startnummer der Endrunde")
def _(c):
    s = stand(c)
    assert int(s["vorschau"]["kennung"]) in s["endrundenfeld"]


@schritt("die Kennung ist eine Uhrzeit")
def _(c):
    assert re.fullmatch(r"\d\d:\d\d", vorschau(c)["kennung"]), vorschau(c)["kennung"]


@schritt("hervorgehoben steht „{t}“")
def _(c, t):
    gleich(vorschau(c)["hervorgehoben"], t, "Hervorgehoben")


@schritt("beginnt die hervorgehobene Zeile mit „{t}“")
def _(c, t):
    assert vorschau(c)["hervorgehoben"].startswith(t), vorschau(c)["hervorgehoben"]


@schritt("beginnt auf Sendung die hervorgehobene Zeile mit „{t}“")
def _(c, t):
    assert stand(c)["sendung"]["hervorgehoben"].startswith(t), stand(c)["sendung"]["hervorgehoben"]


@schritt("beginnt die Flagge mit „{t}“", "die Flagge beginnt mit „{t}“")
def _(c, t):
    assert vorschau(c)["flagge"].startswith(t), vorschau(c)["flagge"]


@schritt("trägt jede Zeile eine Flagge, die mit „{t}“ beginnt")
def _(c, t):
    zeilen = alle_seiten(c)
    assert zeilen and all(z["flagge"].startswith(t) for z in zeilen), [z["flagge"] for z in zeilen]
    assert all(z["rechtsUnten"] for z in zeilen), "Herkunft fehlt in Worten"


@schritt("ist keine Flagge zu sehen")
def _(c):
    gleich(vorschau(c)["flagge"], "", "Flagge")


@schritt("alle Seiten zusammen nennen {n:d} {wen} mit Namen", "nennen alle Seiten zusammen {n:d} {wen} mit Namen")
def _(c, n, wen):
    zeilen = alle_seiten(c)
    gleich(len(zeilen), n, wen)
    assert all(z["mitte"].strip() and (wen != "Paare" or " / " in z["mitte"]) for z in zeilen)
    gleich(len({z["links"] for z in zeilen}), n, "verschiedene Einträge")


@schritt("jede Zeile nennt einen Namen")
def _(c):
    assert all(z["mitte"] for z in alle_seiten(c))


@schritt("jede Zeile enthält „{t}“")
def _(c, t):
    for z in alle_seiten(c):
        assert t in " ".join((z["links"], z["mitte"], z["rechts"], z["rechtsUnten"])), z


@schritt("stehen auf der Seite die Plätze {a:d} bis {b:d}")
def _(c, a, b):
    gleich([z["rang"] for z in vorschau(c)["zeilen"]], list(range(a, b + 1)), "Plätze")


@schritt("beginnt die Seite nach Platz {n:d}")
def _(c, n):
    gleich(vorschau(c)["zeilen"][0]["rang"], n + 1, "erster Platz der Seite")


@schritt("steht in den ersten beiden Zeilen der Platz „{t}“")
def _(c, t):
    gleich([z["links"] for z in vorschau(c)["zeilen"][:2]], [t, t], "Plätze")


@schritt("hat die letzte Zeile den Platz „{t}“")
def _(c, t):
    gleich(vorschau(c)["zeilen"][-1]["links"], t, "Platz")


@schritt("die letzte Zeile zeigt „{t}“ und keine Zahlen")
def _(c, t):
    z = vorschau(c)["zeilen"][-1]
    assert t in (z["rechts"], z["rechtsUnten"]) and not z["werte"], z


@schritt("die erste Zeile beginnt mit „{t}“")
def _(c, t):
    gleich(vorschau(c)["zeilen"][0]["links"], t, "erste Zeile")


@schritt("heißen die Spalten „{t}“")
def _(c, t):
    gleich(", ".join(vorschau(c)["spalten"]).replace("\u00a0", " "), t, "Spalten")


@schritt("in jeder Zeile ergeben die Tänze die Summe")
def _(c):
    zeilen = vorschau(c)["zeilen"]
    assert zeilen
    for z in zeilen:
        w = [zahl(x) for x in z["werte"]]
        gleich(sum(w[:-1]), w[-1], "Summe von „%s“" % z["mitte"])


# --- Kiss and Cry ---------------------------------------------------------

def offene(s):
    return sum(1 for z in s["zeilen"] if z["rechts"])


@schritt("ist kein Punktefeld aufgedeckt")
def _(c):
    s = vorschau(c)
    gleich(s["form"], "punkte", "Form")
    gleich(offene(s), 0, "offene Felder")


@schritt("ich so oft sende, bis alle Felder offen sind")
def _(c):
    c.offen = []
    for _ in range(vorschau(c)["seiten"]):
        assert c.stand.tu("sende")["ok"]
        c.offen.append(offene(stand(c)["sendung"]))


@schritt("ist bei jedem Senden genau ein Feld dazugekommen")
def _(c):
    gleich(c.offen, list(range(len(stand(c)["sendung"]["zeilen"]) + 1)), "offene Felder")


@schritt("die letzten Felder heißen „{t}“")
def _(c, t):
    soll = t.split(", ")
    gleich([z["mitte"] for z in stand(c)["sendung"]["zeilen"]][-len(soll):], soll, "Felder")


@schritt("die Punktefelder heißen „{a}“ und danach „{b}“")
def _(c, a, b):
    zeilen = stand(c)["sendung"]["zeilen"]
    gleich([z["links"] for z in zeilen[:4]], a.split(", "), "Kategorien")
    gleich([z["mitte"] for z in zeilen[4:]], b.split(", "), "letzte Felder")


@schritt("der Platz steht mit „{t}“")
def _(c, t):
    gleich(stand(c)["sendung"]["zeilen"][-1]["rechtsUnten"], t, "Zusatz am Platz")


@schritt("die Kategorien ergeben die Gesamtpunkte")
def _(c):
    z = [zahl(x["rechts"].replace("−", "-")) for x in stand(c)["sendung"]["zeilen"][:-1]]
    assert abs(sum(z[:-1]) - z[-1]) < 0.0005, z


# --- Sendung und Freigabe -------------------------------------------------

@schritt("ist die Sendung leer", "die Sendung ist leer")
def _(c):
    gleich(stand(c)["sendung"]["form"], "leer", "Sendung")


@schritt("ist auf Sendung noch „{t}“", "ist auf Sendung „{t}“", "auf Sendung ist „{t}“")
def _(c, t):
    s = stand(c)
    gleich(s["sendewahl"]["bild"], t, "auf Sendung")
    assert s["sendung"]["form"] != "leer"


@schritt("liegt „{t}“ in der Vorschau", "„{t}“ liegt in der Vorschau")
def _(c, t):
    gleich(stand(c)["wahl"]["bild"], t, "Vorschau")


@schritt("liegt das {n:d}. Paar der Endrunde in der Vorschau")
def _(c, n):
    s = stand(c)
    gleich(s["wahl"]["bild"], "Paar", "Vorschau")
    gleich(s["wahl"]["startnummer"], s["endrundenfeld"][n - 1], "Startnummer")


@schritt("ist auf Sendung das {n:d}. Paar der Liste")
def _(c, n):
    s = stand(c)
    gleich(s["sendung"]["kennung"], str(sorted(s["endrundenfeld"])[n - 1]), "Startnummer")


@schritt("ist das Ergebnis gesperrt", "das Ergebnis ist gesperrt")
def _(c):
    gleich(stand(c)["freigabe"], "gesperrt", "Freigabe")


@schritt("ist das Ergebnis ganz freigegeben", "das Ergebnis ist ganz freigegeben")
def _(c):
    gleich(stand(c)["freigabe"], "alles", "Freigabe")


@schritt("das Ergebnis wieder gesperrt ist")
def _(c):
    c.stand.tu("freigabe", an=False)


@schritt("ist nur die Siegerehrung freigegeben")
def _(c):
    gleich(stand(c)["freigabe"], "Siegerehrung", "Freigabe")


@schritt("das Steuerfenster meldet „{t}“")
def _(c, t):
    assert t in stand(c)["hinweise"], stand(c)["hinweise"]


@schritt("meldet das Steuerfenster rot „{t}“")
def _(c, t):
    treffer = [z for z in stand(c)["hinweise"].split("<br>") if t in z]
    assert treffer and "font-weight:bold" in treffer[0], stand(c)["hinweise"]


@schritt("ist das Testbild {wie}")
def _(c, wie):
    gleich(stand(c)["testbild"], wie == "an", "Testbild")


@schritt("läuft die Ausgabe")
def _(c):
    assert stand(c)["ausgabe"]


@schritt("läuft die Ausgabe nicht")
def _(c):
    assert not stand(c)["ausgabe"]


@schritt("ist die Ausgabe leer")
def _(c):
    gleich(stand(c)["ausgabeszene"]["form"], "leer", "Ausgabe")


@schritt("ist die Ausgabe leer und steht still")
def _(c):
    s = stand(c)
    gleich(s["ausgabeszene"]["form"], "leer", "Ausgabe")
    assert not s["bewegt"]


@schritt("steht das Bild in der Ausgabe sofort")
def _(c):
    s = stand(c)
    assert s["ausgabeszene"]["form"] == "bauchbinde" and not s["bewegt"]


@schritt("liegt die Ausgabe nicht über der Bedienung")
def _(c):
    assert not stand(c)["ausgabeSichtbar"]


@schritt("ist die Ausgabe wieder zu sehen")
def _(c):
    assert stand(c)["ausgabeSichtbar"]


@schritt("steht über dem Sendebild „{t}“")
def _(c, t):
    assert t in stand(c)["sendetitel"], stand(c)["sendetitel"]


@schritt("zeigt die Tafel „{t}“")
def _(c, t):
    gleich(stand(c)["tafel"], t, "Tafel")


@schritt("ist die Auswahl unverändert")
def _(c):
    gleich(stand(c)["wahl"], c.auswahl, "Auswahl")


# --- Fernsteuerung --------------------------------------------------------

@schritt("antwortet das Programm mit {n:d}")
def _(c, n):
    gleich(c.status, n, "HTTP-Status")


@schritt("die Antwort nennt einen Grund")
def _(c):
    assert c.antwort.get("fehler"), c.antwort


@schritt("nennt die Antwort die laufende Ausgabe, die Tafel „{tafel}“ und auf Sendung „{was}“")
def _(c, tafel, was):
    assert c.antwort["ausgabe"] is True
    gleich(c.antwort["tafel"], tafel, "Tafel")
    gleich(c.antwort["sendung"]["bild"], was, "Sendung")


@schritt("nennt die Antwort keine Tafel")
def _(c):
    gleich(c.antwort["tafel"], "", "Tafel")


@schritt("steht „{befehl}“ in der Adressliste")
def _(c, befehl):
    if c.stand.basis is None:
        c.stand.fern("status")
    assert any(a.endswith("/" + befehl) for a in c.stand.adressen), c.stand.adressen


# --- Darstellung ----------------------------------------------------------

@schritt("bleiben im Bild ringsum 5 Prozent frei")
def _(c):
    b, _ = zeichne(c)
    l, o, r, u = messe.rahmen(messe.deckend(b))
    assert l >= 96 and r <= 1920 - 96 and o >= 54 and u <= 1080 - 54, (l, o, r, u)


@schritt("jeder Bildpunkt ist ganz deckend oder ganz durchsichtig")
def _(c):
    gleich(messe.halbdeckend(zeichne(c)[0]), 0, "halb deckende Bildpunkte")


@schritt("jeder Bildpunkt bleibt auch in {b:d}×{h:d} ganz deckend oder ganz durchsichtig")
def _(c, b, h):
    gleich(messe.halbdeckend(zeichne(c, breite=b, hoehe=h)[0]), 0, "halb deckende Bildpunkte")


@schritt("gibt es in {b:d}×{h:d} keine Mischpunkte mit der Key-Farbe")
def _(c, b, h):
    bild, _ = zeichne(c, breite=b, hoehe=h, grund="key")
    assert (bild[0, 0, :3] == messe.KEY).all(), "Der Hintergrund ist nicht die Key-Farbe."
    gleich(messe.mischpunkte(bild), 0, "Mischpunkte")


@schritt("hat helle Schrift auf jeder Balkenfarbe mindestens den Kontrast 4,5")
def _(c):
    b, _ = zeichne(c)
    l, o, r, u = messe.rahmen(messe.deckend(b))
    maske = np.zeros(b.shape[:2], bool)
    _, feldende, _ = messe.feld(b, (zeilenfelder(b)[-1][0] if vorschau(c)["zeilen"] else u - 30) + 5)
    maske[:, feldende + 4:] = True
    farben = messe.farben(b, maske)
    schrift = [f for a, f in farben if a > 0.002 and messe.helligkeit(f) > 0.6]
    grund = [f for a, f in farben if a > 0.005 and messe.helligkeit(f) < 0.35]
    assert schrift and grund, farben[:8]
    schlechtester = min(messe.kontrast(s, g) for s in schrift for g in grund)
    assert schlechtester >= 4.5, "Kontrast nur %.1f" % schlechtester


def zeilenfelder(b):
    """(oben, unten, Farbe) der Felder ganz links in einer Liste, ohne Kopf."""
    l, o, r, u = messe.rahmen(messe.deckend(b))
    spalte = b[:, l + 4, :3]
    aus, von = [], o
    for y in range(o + 1, u + 1):
        if y == u or np.abs(spalte[y] - spalte[von]).max() > 8:
            if y - von >= 40:
                aus.append((von, y, tuple(int(x) for x in spalte[von])))
            von = y
    return aus[1:] if len(aus) > 1 else aus


@schritt("die Schrift in den farbigen Feldern links hat mindestens den Kontrast 4,5")
def _(c):
    b, _ = zeichne(c)
    felder = zeilenfelder(b)
    assert felder
    for o, u, farbe in felder:
        l, r, _ = messe.feld(b, o + 4 if u - o < 60 else o + 10)
        maske = np.zeros(b.shape[:2], bool)
        maske[o:u, l:r] = True
        ziffern = max((messe.kontrast(f, farbe) for a, f in messe.farben(b, maske) if a > 0.01))
        assert ziffern >= 4.5, "Feld %s: Kontrast nur %.1f" % (farbe, ziffern)


def farbname(f):
    r, g, b = f
    if max(f) - min(f) <= 30:
        return "silber" if min(f) > 170 else "grau"
    if b > r + 40:
        return "blau"
    if r > 200 and g > 0.72 * r and b < 90:
        return "gold"
    if r > 160 and 0.5 * r < g < 0.72 * r:
        return "bronze"
    return str(f)


@schritt("ist das Feld von Zeile {n:d} {farbe}", "das Feld von Zeile {n:d} ist {farbe}")
def _(c, n, farbe):
    gleich(farbname(zeilenfelder(zeichne(c)[0])[n - 1][2]), farbe, "Farbe")


@schritt("ist das Feld der letzten Zeile {farbe}")
def _(c, farbe):
    gleich(farbname(zeilenfelder(zeichne(c)[0])[-1][2]), farbe, "Farbe")


@schritt("ist das Feld links nicht gold")
def _(c):
    b, _ = zeichne(c)
    _, _, _, u = messe.rahmen(messe.deckend(b))
    assert farbname(messe.feld(b, u - 30)[2]) != "gold"


def geschlossen(b):
    maske = messe.deckend(b)
    l, o, r, u = messe.rahmen(maske)
    return all(maske[o:u, x].all() for x in (l + 5, (l + r) // 2, r - 5))


@schritt("ist die Tafel von oben bis unten geschlossen")
def _(c):
    assert geschlossen(zeichne(c)[0])


@schritt("sind die Ziffern im Bild mindestens {n:d} Punkte hoch")
def _(c, n):
    b, _ = zeichne(c)
    l, o, r, u = messe.rahmen(messe.deckend(b))
    hoehen = [e - a for a, e in messe.schriftzeilen(b, l + 6, l + 110) if a > o + 140]
    assert hoehen and min(hoehen) >= n, hoehen


@schritt("im Bild ist kein Text gekürzt", "ist im Bild kein Text gekürzt")
def _(c):
    gleich(zeichne(c)[1], [], "gekürzte Texte")


@schritt("hinter den Startnummern ist kein Hintergrundbild")
def _(c):
    b = zeichne(c)[0]
    hoehe, breite = b.shape[:2]
    for y, x in ((5, 5), (hoehe - 6, breite - 6), (hoehe // 2, 20)):
        gleich(int(b[y, x].max()), 0, "Bildpunkt %d/%d" % (x, y))


@schritt("ist im Bild höchstens der Verein gekürzt")
def _(c):
    s = vorschau(c)
    for name in [s["titel"]] if not s["zeilen"] else [z["mitte"] for z in s["zeilen"]]:
        assert "Hohenberg-Schwarzenfeld" in name and "Müller-Lüdenscheidt" in name, name
    namen = [t for t in zeichne(c)[1] if "Schwarzenfeld" in t or "Lüdenscheidt" in t]
    gleich(namen, [], "gekürzte Namen")


@schritt("liegt die Grafik im unteren Drittel und lässt höchstens 7 Prozent Rand")
def _(c):
    b, _ = zeichne(c)
    _, o, _, u = messe.rahmen(messe.deckend(b))
    assert o > 720 and 1080 - u <= 0.07 * 1080, (o, u)


@schritt("ist die Grafik schmaler als die halbe Bildbreite")
def _(c):
    l, _, r, _ = messe.rahmen(messe.deckend(zeichne(c)[0]))
    assert r - l < 960, r - l


@schritt("steht der Doppelpunkt der Uhr um „{a}“ und um „{b}“ an derselben Stelle")
def _(c, a, b):
    c.stand.tu("waehle", "Uhr")
    mitten = []
    for zeit in (a, b):
        c.stand.tu("merke", zeit, titel=zeit)
        bild, _ = zeichne(c, zeit)
        hell = (messe.helligkeit(bild[:, :, :3]) > 0.7) & messe.deckend(bild)
        zeichen = messe.abschnitte(hell.any(axis=0), 3)
        gleich(len(zeichen), 5, "Zeichen auf der Uhr")
        mitten.append(sum(zeichen[2]) / 2)
    assert abs(mitten[0] - mitten[1]) <= 1, mitten


@schritt("ist der Balken auf Sendung noch „{farbe}“")
def _(c, farbe):
    gleich(stand(c)["balken"], farbe, "Balkenfarbe")


@schritt("ist der Balken auf Sendung nicht mehr „{farbe}“")
def _(c, farbe):
    assert stand(c)["balken"] != farbe


# --- Bewegung -------------------------------------------------------------

def merke(c, was, name):
    """Legt die Einblendung in die Vorschau und merkt sie unter `name`."""
    if was == "nichts":
        return
    c.stand.tu("waehle", was)
    assert vorschau(c)["form"] != "leer"
    c.stand.tu("merke", name)


@schritt("dauert der Wechsel von „{von}“ zu „{nach}“ zwischen {a:d} und {b:d} ms")
def _(c, von, nach, a, b):
    merke(c, von, "von")
    merke(c, nach, "nach")
    c.von, c.nach = [n if w != "nichts" else "leer" for w, n in ((von, "von"), (nach, "nach"))]
    dauer = uebergang(c, c.von, c.nach)["dauer"]
    assert a <= dauer <= b, "%s ms" % dauer


@schritt("dauert der Wechsel zum nächsten Paar zwischen {a:d} und {b:d} ms")
def _(c, a, b):
    c.stand.tu("blaettere", "paar", um=-99)
    merke(c, "Paar", "von")
    c.stand.tu("blaettere", "paar")
    merke(c, "Paar", "nach")
    c.von, c.nach = "von", "nach"
    dauer = uebergang(c, c.von, c.nach)["dauer"]
    assert a <= dauer <= b, "%s ms" % dauer


@schritt("er beginnt genau beim alten und endet genau beim neuen Bild")
def _(c):
    for anteil, name in ((0, c.von), (1, c.nach)):
        assert (uebergang(c, c.von, c.nach, anteil) == zeichne(c, name)[0]).all(), name


@schritt("unterwegs ist jeder Bildpunkt ganz deckend oder ganz durchsichtig")
def _(c):
    for anteil in (0.15, 0.4, 0.65, 0.9):
        gleich(messe.halbdeckend(uebergang(c, c.von, c.nach, anteil)), 0, "halb deckende Bildpunkte")


@schritt("unterwegs verschwindet nirgends ein Stück, das vorher und nachher da ist")
def _(c):
    bleibt = messe.deckend(zeichne(c, c.von)[0]) & messe.deckend(zeichne(c, c.nach)[0])
    for anteil in (0.2, 0.5, 0.8):
        assert messe.deckend(uebergang(c, c.von, c.nach, anteil))[bleibt].all(), anteil


@schritt("wächst „{was}“ beim Einblenden stetig")
def _(c, was):
    merke(c, was, "nach")
    flaechen = [int(messe.deckend(uebergang(c, "leer", "nach", a / 8)).sum()) for a in range(9)]
    gleich(flaechen, sorted(flaechen), "belegte Fläche")
    assert len(set(flaechen)) >= 6, "baut sich nicht in Schritten auf: %s" % flaechen


@schritt("bleibt „{was}“ beim Blättern auf Seite 2 und zurück geschlossen")
def _(c, was):
    merke(c, was, "eins")
    c.stand.tu("blaettere", "seite")
    c.stand.tu("merke", "zwei")
    for von, nach in (("eins", "zwei"), ("zwei", "eins")):
        for a in range(1, 12):
            assert geschlossen(uebergang(c, von, nach, a / 12)), "%s nach %s bei %d/12" % (von, nach, a)


@schritt("dauert das Einblenden des Siegers {a:d} bis {b:d} ms")
def _(c, a, b):
    c.stand.tu("waehle", "Siegerehrung")
    for _ in range(9):
        if vorschau(c)["sieger"]:
            break
        c.stand.tu("blaettere", "platz")
    assert vorschau(c)["sieger"]
    c.stand.tu("merke", "nach")
    c.lauf = uebergang(c, "leer", "nach")
    assert a <= c.lauf["dauer"] <= b, c.lauf


@schritt("nach dem Aufbau läuft nur noch der Lichtstreif")
def _(c):
    assert c.lauf["aufbau"] <= 700, c.lauf
    fertig = zeichne(c, "nach")[0]
    anteil = (c.lauf["aufbau"] / c.lauf["dauer"] + 1) / 2
    unterwegs = uebergang(c, "leer", "nach", anteil)
    assert (messe.deckend(unterwegs) == messe.deckend(fertig)).all(), "Die Fläche ändert sich noch."
    assert (unterwegs != fertig).any(), "Kein Lichtstreif zu sehen."


@schritt("klappt sie in {a:d} bis {b:d} ms auf")
def _(c, a, b):
    c.stand.tu("merke", "mit Tafel", quelle="ausgabe")
    dauer = uebergang(c, "vor der Tafel", "mit Tafel")["dauer"]
    assert a <= dauer <= b, "%s ms" % dauer
    halb = messe.deckend(uebergang(c, "vor der Tafel", "mit Tafel", 0.4)).sum()
    assert 0 < halb < messe.deckend(zeichne(c, "mit Tafel")[0]).sum(), "springt statt zu klappen"


# --- Signalweg ------------------------------------------------------------

_signal = {}


@schritt("die Signalprobe „{teil}“ läuft")
def _(c, teil):
    if teil not in _signal:
        e = umgebung()
        if teil == "sdi":
            attrappen = os.environ.get("TZ_ATTRAPPEN", "")
            if not os.path.isdir(attrappen):
                c.scenario.skip("TZ_ATTRAPPEN nennt keine nachgebaute Kartenbibliothek (nur Linux)")
                return
            e["LD_LIBRARY_PATH"] = attrappen
            e["TZ_DECKLINK_WEG"] = os.path.join(c.ordner, "weg")
        lauf = subprocess.run([programm(), "--video-signale", teil], env=e, capture_output=True, text=True,
                              encoding="utf-8", timeout=120)
        _signal[teil] = lauf.stdout + lauf.stderr
    c.bericht = _signal[teil]


@schritt("meldet sie „{t}“", "sie meldet „{t}“")
def _(c, t):
    treffer = [z for z in c.bericht.splitlines() if t in z]
    assert treffer and not any("FEHLER" in z for z in treffer), treffer or c.bericht


@schritt("sie meldet keinen Fehler")
def _(c):
    assert "FEHLER" not in c.bericht, c.bericht


@schritt("hat {name} höchstens {n:d} Prozent ausgefallene Bilder")
def _(c, name, n):
    m = re.search(r"^%s: (\d+) Bilder gesendet, (\d+) ausgefallen" % name, c.bericht, re.M)
    assert m, c.bericht
    gesendet, aus = int(m.group(1)), int(m.group(2))
    assert gesendet > 80 and 100 * aus <= n * (gesendet + aus), m.group(0)


@schritt("enthält das Testbild Schwarz, Weiß und ein durchsichtiges Feld")
def _(c):
    pfad = c.stand.datei()
    c.stand.tu("testbild", datei=pfad, nummer=1)
    b = messe.lade(pfad)
    da = messe.deckend(b)
    for farbe in ((0, 0, 0), (255, 255, 255)):
        assert ((b[:, :, :3] == farbe).all(axis=2) & da).sum() > 1000, farbe
    assert (~da).sum() > 1000, "kein Key-Feld"


@schritt("zwei Bilder des Testbilds nacheinander sind verschieden")
def _(c):
    bilder = []
    for nr in (1, 2):
        pfad = c.stand.datei()
        c.stand.tu("testbild", datei=pfad, nummer=nr)
        bilder.append(messe.lade(pfad))
    assert (bilder[0] != bilder[1]).any()


@schritt("prüft das jemand am Gerät")
def _(c):
    raise AssertionError("Dieser Schritt darf nie laufen.")


# --- Formation ------------------------------------------------------------

@schritt("es ist die {n:d}. Formation der Startfolge gewählt")
def _(c, n):
    c.stand.tu("blaettere", "paar", um=-99)
    if n > 1:
        c.stand.tu("blaettere", "paar", um=n - 1)


@schritt("der Untertitel enthält kein „{t}“", "enthält der Untertitel kein „{t}“")
def _(c, t):
    assert t not in vorschau(c)["untertitel"], vorschau(c)["untertitel"]


@schritt("enthält die Zeile darüber kein „{t}“")
def _(c, t):
    assert t not in vorschau(c)["oberzeile"], vorschau(c)["oberzeile"]


@schritt("nennt keine Zeile rechts „{t}“")
def _(c, t):
    for z in alle_seiten(c):
        assert t not in z["rechts"] + z["rechtsUnten"], z


@schritt("der Platz liegt zwischen {a:d} und {b:d}")
def _(c, a, b):
    platz = stand(c)["sendung"]["zeilen"][-1]["rechts"]
    assert a <= int(platz.rstrip(".")) <= b, platz


@schritt("nennt die Zeile darüber die höchste Summe des Zwischenstands")
def _(c):
    oben = vorschau(c)["oberzeile"]
    c.stand.tu("waehle", "Zwischenstand")
    beste = alle_seiten(c)[0]["werte"][-1]
    assert oben.endswith("Score to beat: " + beste), (oben, beste)


@schritt("ist nur die {n:d}. Formation der Startfolge hervorgehoben")
def _(c, n):
    hervor = [z["mitte"] for z in alle_seiten(c) if z["hervor"]]
    c.stand.tu("waehle", "Einteilung")
    folge = [z["mitte"] for z in alle_seiten(c)]
    c.stand.tu("waehle", "Zwischenstand")
    gleich(hervor, [folge[n - 1]], "hervorgehoben")


@schritt("trägt kein Platz eine Medaillenfarbe")
def _(c):
    for z in alle_seiten(c):
        assert z["rang"] > 3, z


@schritt("steht unter der Liste „{t}“")
def _(c, t):
    assert t in vorschau(c)["legende"], vorschau(c)["legende"]


@schritt("nennt jede Zeile die Nation neben der Flagge")
def _(c):
    for z in alle_seiten(c):
        gleich(z["flagge"], "land/" + z["kuerzel"], "Nation")


@schritt("sind auf Sendung {n:d} Felder offen und der Platz verdeckt")
def _(c, n):
    s = stand(c)["sendung"]
    gleich(s["form"], "punkte", "Form")
    gleich(offene(s), n, "offene Felder")
    gleich(s["zeilen"][-1]["rechts"], "", "Platz")


@schritt("ich {n:d} Mal sende")
def _(c, n):
    for _ in range(n):
        assert c.stand.tu("sende")["ok"]


@schritt("trägt der Platz auf Sendung keine Medaillenfarbe")
def _(c):
    platz = stand(c)["sendung"]["zeilen"][-1]
    assert platz["rechts"] and platz["rang"] > 3, platz


@schritt("ich von selbst alle {n:d} Sekunden aufdecken lasse")
def _(c, n):
    c.stand.tu("aufdecken", sekunden=n)
    assert c.stand.tu("sende")["ok"]


@schritt("ich {n:d} Seiten zurückblättere")
def _(c, n):
    c.stand.tu("blaettere", "seite", um=-n)


@schritt("sind auf Sendung alle Felder offen")
def _(c):
    s = stand(c)["sendung"]
    gleich(offene(s), len(s["zeilen"]), "offene Felder")


@schritt("es liegt ein Logo im Format {format} auf")
def _(c, format):
    if format != "ohne":
        b, h = (int(x) * 200 for x in format.split(":"))
        pfad = os.path.join(c.ordner, "logo-%dx%d.png" % (b, h))
        messe.Image.new("RGB", (b, h), (20, 90, 60)).save(pfad)
        neu(c, logo=pfad)
        c.stand.tu("lage", "Formation Vorrunde")


@schritt("die Musik heißt „{musik}“, der Trainer „{trainer}“")
def _(c, musik, trainer):
    c.stand.tu("musik", musik, trainer=trainer)


@schritt("steht im Bild unter dem Namen „{t}“")
def _(c, t):
    gleich(c.stand.tu("bild", "vorschau", datei=c.stand.datei())["zeile"], t, "zweite Zeile")


@schritt("die Lagen sind „{lagen}“")
def _(c, lagen):
    for lage in lagen.split(", "):
        c.stand.tu("lage", lage)


@schritt("die Einblendungen englisch werden")
def _(c):
    c.stand.tu("sprache", "en")


@schritt("die Veranstaltung dauert zwei Tage")
def _(c):
    c.stand.tu("mehrtaegig")


def texte(c):
    """Alle Texte der Vorschau hintereinander."""
    def sammle(x):
        if isinstance(x, str):
            return [x]
        return [t for y in (x.values() if isinstance(x, dict) else x if isinstance(x, list) else []) for t in sammle(y)]
    v = vorschau(c)
    assert v["form"] != "leer", v["hinweis"]
    return "\n".join(sammle(v))


@schritt("steht im Bild „{t}“")
def _(c, t):
    assert t in texte(c), texte(c)


@schritt("steht nirgends {liste}")
def _(c, liste):
    alles = texte(c)
    for wort in re.findall("„(.*?)“", liste):
        assert wort not in alles, "%s in: %s" % (wort, alles)


@schritt("ist der Name mindestens {n:d} Bildpunkte groß und größer als die Zeile darunter")
def _(c, n):
    b = c.stand.tu("bild", "vorschau", datei=c.stand.datei())
    assert b["namensgroesse"] >= n and b["namensgroesse"] > b["untergroesse"], b


@schritt("steht im Balken der Name „{name}“")
def _(c, name):
    gleich(c.stand.tu("bild", "vorschau", datei=c.stand.datei())["namen"], [name], "Namen im Balken")


@schritt("steht im Balken der volle Name")
def _(c):
    gleich(c.stand.tu("bild", "vorschau", datei=c.stand.datei())["namen"], [vorschau(c)["titel"]], "Namen im Balken")


@schritt("nimmt das Logo höchstens {n:d} Bildpunkte ein")
def _(c, n):
    b = c.stand.tu("bild", "vorschau", datei=c.stand.datei())
    assert b["logobreite"] <= n, b


# --- Grafiksätze der Verbände ---------------------------------------------------

@step("ich den Grafiksatz „{satz}“ wähle")
def _(c, satz):
    c.stand.tu("vorlage", "satz:" + satz)


@step("ich den Grafiksatz „“ wähle")
def _(c):
    c.stand.tu("vorlage", "")


@step("ich für dieses Turnier den Grafiksatz „{satz}“ wähle")
def _(c, satz):
    c.stand.tu("turniervorlage", "satz:" + satz)


@step("ich zum {nr:d}. Turnier wechsle")
def _(c, nr):
    c.stand.tu("turnier", str(nr - 1))


@step("die Turnierform ist „{form}“")
def _(c, form):
    c.stand.tu("turnierform", form)


@step("gilt der Grafiksatz „{satz}“")
def _(c, satz):
    gleich(stand(c)["vorlage"], "satz:" + satz, "Grafiksatz")


@step("die Veranstaltung enthält keine Vorlage als Inhalt")
def _(c):
    gleich(stand(c)["vorlagenInDatei"], 0, "Vorlagen in der Veranstaltung")


@step("das Bild sieht anders aus als im Auslieferungszustand")
def _(c):
    mit, _g = zeichne(c)
    satz = stand(c)["vorlage"]
    c.stand.tu("vorlage", "")
    ohne, _g = zeichne(c)
    c.stand.tu("vorlage", satz)
    assert np.mean(np.any(mit != ohne, axis=2)) > 0.05, "Der Satz ändert das Bild kaum."


@step("schlägt das Steuerfenster „{satz}“ vor")
def _(c, satz):
    gleich(stand(c)["vorschlag"], "Vorschlag: " + satz, "Vorschlag")


# Felder des Bildes 1920 x 1080 (links, oben, rechts, unten) im Kiss and Cry der WDSF.
WDSF_FELDER = {"TQ": (374, 926, 500, 980), "MM": (614, 926, 740, 980), "PS": (834, 926, 960, 980), "CP": (1053, 926, 1180, 980),
               "Gesamt": (1410, 926, 1600, 986), "Platz": (1572, 804, 1656, 864)}


@step("erscheinen beim Aufdecken im Bild nacheinander „{felder}“")
def _(c, felder):
    def bild():
        b, gekuerzt = zeichne(c)
        assert not gekuerzt, "Gekürzt: %s" % gekuerzt
        return b.astype(int)
    leer = bild()
    folge, offen = [], set()
    for _i in range(stand(c)["vorschau"]["seiten"] - 1):
        c.stand.tu("blaettere", "seite")
        jetzt = bild()
        neu = [n for n, (l, o, r, u) in WDSF_FELDER.items()
               if n not in offen and np.abs(jetzt[o:u, l:r] - leer[o:u, l:r]).max() > 30]
        assert len(neu) <= 1, "Auf einmal aufgedeckt: %s" % neu
        offen.update(neu)
        folge += neu
    gleich(", ".join(folge), felder, "Reihenfolge im Bild")


@step("trägt jede Zeile ihre Startnummer")
def _(c):
    nummern = [z["nummer"] for z in vorschau(c)["zeilen"]]
    assert nummern and all(n.isdigit() for n in nummern), "Startnummern: %s" % nummern
    feld = {str(n) for n in stand(c)["endrundenfeld"]}
    assert set(nummern) & feld, "Keine Startnummer der Endrunde: %s" % nummern


def bildtexte(c):
    """Bild und Texte des Satzes darin: je Text Name, Inhalt, Zeile, Größe, Farbe und Feld."""
    pfad = c.stand.datei()
    antwort = c.stand.tu("bild", "vorschau", datei=pfad)
    return messe.lade(pfad), antwort["texte"]


def lesbar(b, t):
    """Schlechtester Kontrast des Texts zu dem Streifen gleich links neben ihm (Verläufe gehen von oben nach unten)."""
    l, o, _, u = t["feld"]
    mitte, halb = (o + u) / 2, t["groesse"] * 0.4
    grund = b[int(mitte - halb):int(mitte + halb), int(l) - 6:int(l) - 2]
    assert (grund[:, :, 3] == 255).all(), "Hinter „%s“ ist keine Fläche." % t["inhalt"]
    return min(messe.kontrast(t["farbe"], f) for f in grund[:, :, :3].reshape(-1, 3))


def pruefe_lesbar(b, texte, inhalt):
    treffer = [t for t in texte if t["inhalt"] == inhalt]
    gleich(len(treffer), 1, "„%s“ in %s" % (inhalt, [t["inhalt"] for t in texte]))
    k = lesbar(b, treffer[0])
    assert k >= 4.5, "Kontrast von „%s“ nur %.1f" % (inhalt, k)
    return treffer[0]


@step("stehen im Bild lesbar die Texte „{liste}“")
def _(c, liste):
    b, texte = bildtexte(c)
    for inhalt in liste.split(", "):
        pruefe_lesbar(b, texte, inhalt)


@step("steht über dem Balken lesbar „{inhalt}“")
def _(c, inhalt):
    b, texte = bildtexte(c)
    t = pruefe_lesbar(b, texte, inhalt)
    assert t["groesse"] >= 28 and t["feld"][3] <= 845, t


def streifenfarbe(c):
    b, texte = bildtexte(c)
    t = [x for x in texte if x["name"] == "Zeile darüber"][0]
    return b[int(t["feld"][1]) + 8, int(t["feld"][0]) - 10, :3]


# Akzent der Sätze (Gold) für den ersten Platz.
GOLD = {"dtv": (192, 162, 86)}


@step("ist der Streifen darüber in der Farbe des Siegers")
def _(c):
    satz = stand(c)["vorlage"].split(":")[1]
    abstand = np.abs(streifenfarbe(c) - np.array(GOLD.get(satz, (232, 176, 32)))).max()
    assert abstand <= 3, streifenfarbe(c)


@step("ist der Streifen darüber nicht in der Farbe des Siegers")
def _(c):
    satz = stand(c)["vorlage"].split(":")[1]
    abstand = np.abs(streifenfarbe(c) - np.array(GOLD.get(satz, (232, 176, 32)))).max()
    assert abstand > 40, streifenfarbe(c)


@step("ich Platz {n:d} der Siegerehrung wähle")
def _(c, n):
    blaettere_bis(c, "platz", lambda s: s["vorschau"]["rang"] == n)


@step("nennt der Titel {wie} „{t}“")
def _(c, wie, t):
    assert (t in vorschau(c)["titel"]) == (wie == "auch"), vorschau(c)["titel"]


def zeilentexte(c, inhalt):
    """Zeilen, in denen der Satz diesen Text zeichnet."""
    return sorted(t["zeile"] for t in bildtexte(c)[1] if t["inhalt"] == inhalt)


@step("steht in jeder Zeile des Satzes genau einmal „{t}“")
def _(c, t):
    gleich(zeilentexte(c, t), list(range(len(vorschau(c)["zeilen"]))), "Zeilen mit „%s“" % t)


@step("steht nur in der letzten Zeile des Satzes genau einmal „{t}“")
def _(c, t):
    while stand(c)["wahl"]["seite"] + 1 < vorschau(c)["seiten"]:
        c.stand.tu("blaettere", "seite")
    if not any(t in (z["rechts"], z["rechtsUnten"]) for z in vorschau(c)["zeilen"]):  # Ergebnis: Ende der Endrunde
        c.stand.tu("blaettere", "seite", um=-1)
    gleich(zeilentexte(c, t), [len(vorschau(c)["zeilen"]) - 1], "Zeilen mit „%s“" % t)


@step("ist das Feld links nur in der letzten Zeile grau")
def _(c):
    b = zeichne(c)[0]
    bunt = []
    for i in range(len(vorschau(c)["zeilen"])):
        y = int(312 + 72.4 * i)
        feld = b[y + 8:y + 40, 226:280, :3]
        bunt.append(float(np.median(feld.max(axis=2) - feld.min(axis=2))))
    assert bunt[-1] <= 6 and min(bunt[:-1]) >= 25, bunt


@step("ist das Feld links in keiner Zeile grau")
def _(c):
    while stand(c)["wahl"]["seite"] + 1 < vorschau(c)["seiten"]:
        c.stand.tu("blaettere", "seite")
    b = zeichne(c)[0].astype(int)
    felder = [b[int(312 + 72.4 * i) + 8:int(312 + 72.4 * i) + 40, 226:280, :3] for i in range(len(vorschau(c)["zeilen"]))]
    bunt = [float(np.median(f.max(axis=2) - f.min(axis=2))) for f in felder]
    assert min(bunt) >= 25, bunt


@step("ist über dem Balken nichts")
def _(c):
    b, texte = bildtexte(c)
    assert texte and min(t["feld"][1] for t in texte) >= 840, texte
    assert (b[780:836, 640:1680, 3] == 0).all(), "Über dem Balken steht noch eine Fläche."


@step("stehen im Bild nur die Texte „{liste}“")
def _(c, liste):
    gleich([t["inhalt"] for t in bildtexte(c)[1] if t["inhalt"]], liste.split(", "), "Texte im Bild")


@step("stehen im Bild außer Name, Startnummer und Platz nur „{liste}“")
def _(c, liste):
    texte = [t["inhalt"].lower() for t in bildtexte(c)[1] if t["inhalt"] and t["name"] not in ("Name", "Startnummer", "Platz")]
    gleich(sorted(texte), sorted(liste.lower().split(", ")), "Texte im Bild")


@step("steht im Kopf der Liste die Veranstaltung, darunter „{zeile}“")
def _(c, zeile):
    texte = {t["name"]: t["inhalt"] for t in bildtexte(c)[1]}
    assert texte.get("Veranstaltung") and "Turnier" not in texte, texte
    gleich(texte["Unterzeile"], zeile, "zweite Zeile des Kopfs")


@step("steht in keiner Zeile des Satzes „{t}“, in der letzten steht „{strich}“")
def _(c, t, strich):
    while stand(c)["wahl"]["seite"] + 1 < vorschau(c)["seiten"]:
        c.stand.tu("blaettere", "seite")
    gleich(zeilentexte(c, t), [], "Zeilen mit „%s“" % t)
    gleich(zeilentexte(c, strich), [len(vorschau(c)["zeilen"]) - 1], "Zeilen mit „%s“" % strich)


@step("hat die Schrift über hellem Parkett ringsum mindestens den Kontrast 4,5")
def _(c):
    b = zeichne(c)[0]
    k = messe.umrisskontrast(b[265:])  # unter dem Kopf des Satzes
    assert k >= 4.5, "Kontrast nur %.1f" % k


@step("stehen {n:d} Startnummern auf {seiten:d} Seiten, die Ziffern mindestens {hoehe:d} Bildpunkte hoch")
def _(c, n, seiten, hoehe):
    gleich(vorschau(c)["seiten"], seiten, "Seiten")
    nummern = []
    for i in range(seiten):
        if i:
            c.stand.tu("blaettere", "seite")
        s, (b, gekuerzt) = vorschau(c), zeichne(c)
        gleich(gekuerzt, [], "gekürzte Texte")
        nummern += s["nummern"]
        zeilen = [u - o for o, u in messe.schriftzeilen(b[265:], 96, 1824)]
        assert zeilen and min(zeilen) >= hoehe, "Seite %d: Zeilenhöhen %s" % (i + 1, zeilen)
    gleich((len(nummern), len(set(nummern))), (n, n), "Startnummern")


@step("nennt das Bild {n:d} Startnummern der nächsten Gruppe")
def _(c, n):
    s = vorschau(c)
    gleich((len(s["danach"]), bool(s["danachTitel"])), (n, n > 0), "nächste Gruppe")


@step("heißen die Aufgaben der Reihe nach „{liste}“")
def _(c, liste):
    aufgaben = [s["untertitel"].split(" · ")[0] for s in _offizielle(c)]
    gleich(", ".join(dict.fromkeys(aufgaben)), liste, "Aufgaben")


@step("sagt die Sprechblase von „{stelle}“, dass das Videoprogramm die Farbe durchsichtig macht")
def _(c, stelle):
    t = c.stand.tu("sprechblase", stelle)["text"]
    assert "Videoprogramm macht" in t and "durchsichtig" in t and "Zuschauer" in t, t


@step("nennt die Sprechblase von „{stelle}“ das Videoprogramm")
def _(c, stelle):
    t = c.stand.tu("sprechblase", stelle)["text"]
    assert "Key-Farbe" in t and "Videoprogramm" in t, t


# --- Automatik ohne Bediener ------------------------------------------------

@schritt("ich die Automatik einschalte", "die Automatik läuft")
def _(c):
    c.stand.tu("automatik", an=True)


@schritt("{sekunden:d} Sekunden vergehen", "nach weiteren {sekunden:d} Sekunden")
def _(c, sekunden):
    c.gesehen = c.stand.tu("automatik spulen", sekunden=sekunden)["gesehen"]


@schritt("war „{bild}“ von selbst zu sehen")
def _(c, bild):
    assert bild in [g["bild"] for g in c.gesehen], "Zu sehen war nur: %s" % c.gesehen


@schritt("war „{bild}“ erst nach {sekunden:d} Sekunden zu sehen")
def _(c, bild, sekunden):
    ab = [g["ab"] for g in c.gesehen if g["bild"] == bild]
    assert ab and ab[0] >= sekunden, "„%s“ kam nach %s Sekunden." % (bild, ab)


@schritt("war „{bild}“ nicht zu sehen")
def _(c, bild):
    assert bild not in [g["bild"] for g in c.gesehen], "„%s“ war zu sehen." % bild


@schritt("war nichts zu sehen")
def _(c):
    assert not c.gesehen, "Zu sehen war: %s" % c.gesehen


@schritt("stand dabei „{text}“ im Bild")
def _(c, text):
    assert text in str(c.gesehen), "„%s“ fehlt in %s" % (text, c.gesehen)


@schritt("die Automatik ist {zustand}")
def _(c, zustand):
    assert stand(c)["automatik"] == (zustand == "an"), "Automatik: %s" % stand(c)["automatik"]


@schritt("die Auswahl im Steuerfenster ist unverändert")
def _(c):
    gleich(stand(c)["wahl"], c.wahl_vorher, "Auswahl")


@schritt("ich mir die Auswahl im Steuerfenster merke")
def _(c):
    c.wahl_vorher = stand(c)["wahl"]


@step("zeichnet der Grafiksatz die Einblendung selbst")
def _(c):
    # Der Kopf des Satzes beginnt unter dem der mitgelieferten Einblendung (y 64) und lässt ihre Akzentlinie weg.
    satz = zeichne(c)[0]
    s = stand(c)["vorlage"]
    c.stand.tu("vorlage", "")
    ohne = zeichne(c)[0]
    c.stand.tu("vorlage", s)
    streifen = lambda b: b[66:110, 700:1100]
    assert (streifen(ohne)[:, :, 3] == 255).all(), "Ohne Satz steht oben der gewohnte Kopf."
    oben = streifen(satz)
    leer = (oben[:, :, 3] == 0).all()
    assert leer or not (oben == streifen(ohne)).all(), "Der gewohnte Kopf steht noch da."
    assert (satz[150:170, 700:1100, 3] == 255).all(), "Der Kopf des Satzes fehlt."


@step("ich „Tanz stehen lassen“ einschalte")
def _(c):
    c.stand.tu("tafel", an=True)


@step("steht in der Ausgabe nur die Tafel oben links mit „{tanz}“")
def _(c, tanz):
    s = stand(c)["ausgabeszene"]
    gleich(s["form"], "leer", "Einblendung neben der Tafel")
    gleich(s["tafel1"], tanz, "Tafel oben links")
    assert "Tanz 2 von 5" in s["tafel2"], s["tafel2"]


def _satz(name):
    pfad = os.path.join(os.path.dirname(os.path.abspath(__file__)), *[".."] * 4, "src", "app", "assets", "videosaetze", name, "vorlage.json")
    with open(pfad, encoding="utf-8") as d:
        return json.load(d)["einblendungen"]


def _bedingungen(e):
    return set(e.get("nurFeld", "").split(",")) - {""}


@step("beginnen im Satz „{satz}“ Name und zweite Zeile jeder Bauchbinde an derselben Stelle")
def _(c, satz):
    links = {}
    for bild in ("paar", "offizielle", "siegerehrung", "infotext", "naechstes") + (("kissandcry",) if satz != "dtv" else ()):
        texte = [e for e in _satz(satz)[bild]["elemente"] if e["art"] == "text"]
        namen = [e["x"] for e in texte if "{titel}" in e["text"]]
        unten = [e["x"] for e in texte if "{untertitel" in e["text"]]
        assert namen and (unten or bild == "kissandcry"), bild  # die zweite Zeile ist dort bei der WDSF leer
        assert all(e["text"] == "{titel}" for e in texte if "{titel}" in e["text"]), "%s: vor dem Namen steht noch etwas" % bild
        links[bild] = set(namen + unten)
    assert len(set().union(*links.values())) == 1, links


@step("steht im Satz „{satz}“ in jeder Liste die Flagge direkt vor dem Namen")
def _(c, satz):
    for bild, layout in _satz(satz).items():
        namen = [e for e in layout["elemente"] if e.get("jeZeile") and e.get("text") == "{mitte}"]
        flaggen = [e for e in layout["elemente"] if e.get("jeZeile") and e["art"] == "flagge"]
        mit = [e for e in namen if "!flaggen" not in _bedingungen(e)]
        assert not namen or mit, "%s: kein Name für Listen mit Flaggen" % bild
        for n in mit:
            da = [f for f in flaggen if _bedingungen(f) <= _bedingungen(n) and 0 <= n["x"] - f["x"] - f["b"] <= 24]
            gleich(len(da), 1, "%s: Flaggen direkt vor dem Namen bei x=%s" % (bild, n["x"]))
        for f in flaggen:
            assert any(_bedingungen(f) <= _bedingungen(n) for n in mit), "%s: Flagge ohne Namen" % bild


@step("liegen im Satz „{satz}“ Nation und Punkte bei „{a}“ und „{b}“ an derselben Stelle")
def _(c, satz, a, b):
    def stellen(bild):
        return sorted((e["text"], e["x"], e["b"], e["farbe"]) for e in _satz(satz)[bild]["elemente"]
                      if e.get("text") in ("{nation}", "{gesamt}") and e.get("jeZeile") and not {"!spalte1", "!plaetze"} & _bedingungen(e))
    gleich(len(stellen(b)), 2, "Nation und Punkte")
    gleich(stellen(a), stellen(b), a)


@step("ist die Flagge des Siegers im Bild mindestens {breite:d} breit und {hoehe:d} hoch")
def _(c, breite, hoehe):
    sieger = vorschau(c)["zeilen"][0]
    gleich(sieger["flagge"], "land/ITA", "Flagge des Siegers")
    b = zeichne(c)[0][:, 680:1240, :3].astype(int)  # die Säule des Siegers steht in der Mitte
    gruen = (b[..., 1] > b[..., 0] + 60) & (b[..., 1] > b[..., 2] + 30)
    rot = (b[..., 0] > b[..., 1] + 120) & (b[..., 0] > b[..., 2] + 100)
    ys, xs = np.where(gruen)  # nur der linke Streifen ist grün, das rechte Ende ist rot
    assert len(ys), "keine Flagge gefunden"
    rechts = np.where(rot[(ys.min() + ys.max()) // 2])[0].max()
    ist = (rechts - xs.min() + 1, ys.max() - ys.min() + 1)
    assert ist[0] >= breite and ist[1] >= hoehe, "Flagge %d x %d" % ist


def _offizielle(c):
    """Einmal durch alle Offiziellen und Wertungsrichter."""
    gesehen = []
    while True:
        s = vorschau(c)
        if s["titel"] not in [x["titel"] for x in gesehen]:
            gesehen.append(s)
        if not c.stand.tu("offizieller", um=1)["ok"] or len(gesehen) > 60:
            break
        if vorschau(c)["titel"] == s["titel"]:
            break
    assert len(gesehen) > 3, gesehen
    return gesehen


@step("nennt bei jedem Offiziellen das Bild sein Land genau einmal")
def _(c):
    c.offizielle = _offizielle(c)
    mit = [s for s in c.offizielle if s["flagge"]]  # wer keine Nation eingetragen hat, zeigt keine
    assert len(mit) > 3, c.offizielle
    for s in mit:
        assert s["flagge"].startswith("land/"), s
        land = s["flagge"][5:]
        gleich((s["ohneLand"].split(" · ") + [s["nation"]]).count(land), 1, "Land bei " + s["titel"])


@step("steht bei keinem Wertungsrichter ein Buchstabe")
def _(c):
    wr = [s["untertitel"] for s in c.offizielle if s["untertitel"].startswith("Adjudicator")]
    assert wr, "kein Wertungsrichter dabei"
    assert not [x for x in wr if "(" in x], wr


@step("bei den Offiziellen fehlt die Nation, der Ausrichter kommt aus „{nation}“")
def _(c, nation):
    c.stand.tu("nation", "", ausrichter=nation)


@step("bei den Offiziellen fehlt die Nation, der Ausrichter kommt aus „“")
def _(c):
    c.stand.tu("nation", "", ausrichter="")


@step("ich zu „{name}“ blättere")
def _(c, name):
    for _ in range(60):
        if vorschau(c)["titel"] == name:
            return
        c.stand.tu("offizieller", um=1)
    raise AssertionError("%s steht nicht zur Wahl" % name)


@step("trägt die Vorschau die Flagge „{flagge}“")
def _(c, flagge):
    gleich(vorschau(c)["flagge"], flagge, "Flagge")


@step("meldet das Steuerfenster „{text}“")
def _(c, text):
    assert text in stand(c)["hinweise"], stand(c)["hinweise"]


@step("ich das Hintergrundbild der Vorlage ausschalte")
def _(c):
    c.stand.tu("vorlagengrund", "ohne")


VIDEO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "daten", "hintergrund.mp4")


@step("ich das Hintergrundbild der Vorlage durch ein Video ersetze")
def _(c):
    if os.environ.get("TZ_OHNE_VIDEO") == "1":
        c.scenario.skip("Das Programm ist ohne Qt Multimedia gebaut")
        return
    c.stand.tu("vorlagengrund", "video", datei=os.path.abspath(VIDEO))


@step("ich als Hintergrundvideo eine Datei wähle, die keins ist")
def _(c):
    c.stand.tu("vorlagengrund", "video", datei=os.path.abspath(__file__))


# Das Prüfvideo ist eine Sekunde rot und eine Sekunde blau, dann beginnt es von vorn.
@step("läuft auf Sendung das Hintergrundvideo in Schleife")
def _(c):
    folge = []
    bis = time.monotonic() + 8
    while len(folge) < 4 and time.monotonic() < bis:
        r, g, b = (int(x) for x in zeichne(c, "sendung")[0][1070, 20, :3])
        farbe = "rot" if r > 200 and b < 60 else "blau" if b > 200 and r < 60 else None
        if farbe and farbe != (folge[-1] if folge else None):
            folge.append(farbe)
        time.sleep(0.1)
    assert len(folge) == 4, "gesehen: %s" % folge


@step("steht auf Sendung das Hintergrundbild der Vorlage")
def _(c):
    bilder = [zeichne(c, "sendung")[0][1000:1060, 40:200, :3].copy() for _ in range(2) if not time.sleep(1.1)]
    assert (bilder[0] == bilder[1]).all(), "der Hintergrund bewegt sich"
    r, g, b = (int(x) for x in bilder[0][30, 30])
    assert not (r > 200 and b < 60) and not (b > 200 and r < 60 and g < 60), "das Video steht im Bild"


@step("ist der Hintergrund auf Sendung {wie}")
def _(c, wie):
    ecke = zeichne(c, "sendung")[0][1000:1060, 40:200, 3]
    assert (ecke == (0 if wie == "frei" else 255)).all(), "Hintergrund ist nicht %s" % wie


@step("ich Listen „{was}“ alle {n:d} Sekunden blättern lasse")
def _(c, was, n):
    c.stand.tu("blaettern", was=was, sekunden=n)


@step("steht auf Sendung Seite {seite:d} von {seiten:d}")
def _(c, seite, seiten):
    s = stand(c)
    gleich((s["sendewahl"]["seite"] + 1, s["sendung"]["seiten"]), (seite, seiten), "Seite auf Sendung")


@step("steht die Vorschau auf Seite {seite:d}")
def _(c, seite):
    gleich(stand(c)["wahl"]["seite"] + 1, seite, "Seite der Vorschau")


@step("bis zum letzten Feld gewartet ist")
def _(c):
    for _ in range(60):
        s = stand(c)
        assert s["sendung"]["form"] == "punkte", "vor dem letzten Feld ausgeblendet"
        if s["sendewahl"]["seite"] + 1 >= s["sendung"]["seiten"]:
            return
        c.stand.tu("warte", ms=200)
    raise AssertionError("Das letzte Feld kam nicht.")


@step("trägt nur Platz 1 eine Medaillenfarbe")
def _(c):
    zeilen = vorschau(c)["zeilen"]
    assert len(zeilen) > 3, vorschau(c)
    farbig = {z["links"] for z in zeilen if z["rang"] in (1, 2, 3)}
    gleich(farbig, {"1."}, "Plätze mit Medaillenfarbe")


@step("es ist der letzte Tanz gewählt")
def _(c):
    c.stand.tu("blaettere", "tanz", um=99)


@step("reicht der Balken beim Wechsel zu einem längeren Namen immer über das, was vom Namen zu sehen ist")
def _(c):
    c.stand.tu("waehle", "Paar")
    c.stand.tu("merke", "kurz", titel="Jo Au / Li Bo")
    c.stand.tu("merke", "lang", titel="Maximilian Hohenstein / Annemarie Schwarzenberg")
    alt, neu = zeichne(c, "kurz")[0], zeichne(c, "lang")[0]
    balken = slice(messe.rahmen(messe.deckend(neu))[3] - 156, messe.rahmen(messe.deckend(neu))[3] - 8)

    def schrift(b):
        """Rechtes Ende der hellen Schrift im Balken."""
        teil = b[balken]
        spalten = np.where(((messe.helligkeit(teil[:, :, :3]) > 0.55) & messe.deckend(teil)).any(axis=0))[0]
        return int(spalten.max())
    ende_alt, ende_neu = schrift(alt), schrift(neu)
    assert ende_neu > ende_alt + 200, (ende_alt, ende_neu)
    gesehen = 0
    for i in range(1, 57):
        b = uebergang(c, "kurz", "lang", i / 56)
        if schrift(b) > ende_alt + 4:  # der neue Name ist im Bild
            gesehen += 1
            breite = messe.rahmen(messe.deckend(b[balken]))[2]
            assert breite > ende_neu, "Bild %d von 56: Balken bis %d, Name bis %d" % (i, breite, ende_neu)
    assert gesehen > 10, "der neue Name kam nicht ins Bild"


@step("steht im Feld links jeder Zeile ihre Startnummer")
def _(c):
    s = vorschau(c)
    texte = c.stand.tu("bild", "vorschau", datei=c.stand.datei())["texte"]
    for i, z in enumerate(s["zeilen"]):
        links = [t["inhalt"] for t in texte if t["zeile"] == i and t["feld"][0] < 285]
        gleich(links, [z["nummer"]], "Feld links in Zeile %d" % (i + 1))


@step("steht neben dem Ort {was} Feld für das Land")
def _(c, was):
    # Der Reiter liegt unter dem Kopfbalken; rechts vom Ort (ab x 1480) beginnt das Feld für das Land.
    b = zeichne(c)[0]
    assert messe.deckend(b[215:240, 1300:1340]).all(), "der Reiter mit dem Ort fehlt"
    feld = messe.deckend(b[230:248, 1500:1560])
    assert feld.all() if was == "ein" else not feld.any(), "Feld für das Land: %s" % feld.mean()


@step("die Unterzeile endet mit „{ende}“ und ist mindestens {groesse:d} hoch")
def _(c, ende, groesse):
    texte = c.stand.tu("bild", "vorschau", datei=c.stand.datei())["texte"]
    zeile = next(t for t in texte if t["name"] == "Unterzeile")
    assert zeile["inhalt"].endswith(ende) and zeile["groesse"] >= groesse, zeile


@step("beginnt ihr Auftritt leer und endet beim Standbild des Satzes")
def _(c):
    c.stand.tu("merke", "satzbild")
    assert not messe.deckend(uebergang(c, "leer", "satzbild", 0)).any(), "der Auftritt beginnt nicht leer"
    assert (uebergang(c, "leer", "satzbild", 1) == zeichne(c, "satzbild")[0]).all(), "das letzte Bild ist nicht das des Satzes"

"""Abgleich der digitalen Wertung: abgegebener Bogen gegen gültige Wertung."""
import re

from behave import then, when

from hilfen import drucke, text

ZEIT = re.compile(r"\d\d\.\d\d\.\d{4} \d\d:\d\d")


def vorrunde(blatt):
    """Zeile der Vorrunde in der Übersicht: verglichen, ohne, mit Abweichung, Wertungen, Papier, sonst, Korrekturen."""
    return [int(x) for x in blatt["abschnitte"][0]["zeilen"][0][1:]]


@when("ich den Abgleich der digitalen Wertung drucke")
def s(context):
    drucke(context, "Abgleich der digitalen Wertung")


@when("der Turnierrechner neu startet")
def s(context):
    context.programm.tu("neustart")


@when("der Bogen von Wertungsrichter A zur Korrektur geöffnet wird")
def s(context):
    a = context.programm.stand()["turniere"][0]["wertungsrichterIds"][0]
    assert context.programm.tu("entsperren", turnier=0, runde=0, wr=a)["ok"]


@then("nennt der Abgleich 1 verglichenen Bogen und keine Abweichung")
def s(context):
    assert vorrunde(context.blatt)[:4] == [1, 1, 0, 0], context.blatt
    assert "Keine Abweichung. Verglichene Bögen: 1," in text(context.blatt)


@then("nennt der Abgleich 1 Abweichung mit Startnummer {nr:d}, altem und neuem Wert und Zeitpunkt")
def s(context, nr):
    assert vorrunde(context.blatt)[:4] == [1, 0, 1, 1], context.blatt
    assert "Keine Abweichung" not in text(context.blatt)
    zeile = context.blatt["abschnitte"][1]["zeilen"][0]
    assert zeile[2] == str(nr) and {zeile[3], zeile[4]} == {"Kreuz", "kein Kreuz"}, zeile
    assert ZEIT.fullmatch(zeile[5]), zeile


@then("nennt der Abgleich die Korrektur mit Name und Begründung und keinen verglichenen Bogen")
def s(context):
    assert vorrunde(context.blatt)[0] == 0 and vorrunde(context.blatt)[6] == 1, context.blatt
    assert "Keine Abweichung" not in text(context.blatt)
    korrektur = context.blatt["abschnitte"][2]["zeilen"][0]
    assert korrektur[2:5] == ["Prüfstand", "Tippfehler", "noch nicht"], korrektur

#!/usr/bin/env python3
"""Gibt einen hochgeladenen Build in TestFlight für die internen und die externe Testergruppe frei.

    testflight.py <Versionsnummer> <Buildnummer> <Version in der App>

Wartet, bis Apple den Build verarbeitet hat, gibt ihn sofort intern frei (ohne Prüfung
durch Apple), reicht ihn zur Beta-Prüfung ein und ordnet ihn der externen Gruppe zu. Darf wiederholt werden: Erledigtes wird übersprungen.
Umgebung: ASC_KEY_ID, ASC_ISSUER_ID, ASC_P8 (Pfad), DIGI_APP_ID, DIGI_GRUPPE.
Nur Standardbibliothek und openssl.
"""
import base64
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

ADRESSE = "https://api.appstoreconnect.apple.com"
WARTEN = 45 * 60  # so lange braucht Apple höchstens zum Verarbeiten
HINWEIS = "Neuer Stand der Digi-App, Version {} (steht unten auf der Startseite). Bitte eine Runde wie am Turniertag werten und Auffälliges zurückmelden."
INTERN = "Intern"  # wird angelegt, wenn es noch keine interne Gruppe gibt
EINGEREICHT = {"WAITING_FOR_BETA_REVIEW", "IN_BETA_REVIEW", "BETA_APPROVED", "READY_FOR_BETA_TESTING", "IN_BETA_TESTING"}


class ApiFehler(Exception):
    def __init__(self, status, text):
        super().__init__(f"Apple antwortet {status}: {text}")
        self.status = status
        self.text = text


def b64(daten):
    return base64.urlsafe_b64encode(daten).rstrip(b"=").decode()


def roh(der):
    """ECDSA-Unterschrift von DER (openssl) in r||s zu je 32 Byte (JWT)."""
    assert der[0] == 0x30
    aus, i = b"", 2
    for _ in range(2):
        assert der[i] == 2
        n = der[i + 1]
        aus += int.from_bytes(der[i + 2:i + 2 + n], "big").to_bytes(32, "big")
        i += 2 + n
    return aus


def ausweis():
    jetzt = int(time.time())
    kopf = {"alg": "ES256", "kid": os.environ["ASC_KEY_ID"], "typ": "JWT"}
    inhalt = {"iss": os.environ["ASC_ISSUER_ID"], "iat": jetzt, "exp": jetzt + 600, "aud": "appstoreconnect-v1"}
    text = b64(json.dumps(kopf).encode()) + "." + b64(json.dumps(inhalt).encode())
    der = subprocess.run(["openssl", "dgst", "-sha256", "-sign", os.environ["ASC_P8"]],
                         input=text.encode(), capture_output=True, check=True).stdout
    return text + "." + b64(roh(der))


def rufe(methode, pfad, daten=None, **filter):
    adresse = ADRESSE + pfad + ("?" + urllib.parse.urlencode(filter) if filter else "")
    for versuch in range(5):
        frage = urllib.request.Request(adresse, method=methode, data=None if daten is None else json.dumps({"data": daten}).encode(),
                                       headers={"Authorization": "Bearer " + ausweis(), "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(frage, timeout=60) as antwort:
                text = antwort.read()
                return json.loads(text) if text else {}
        except urllib.error.HTTPError as e:
            text = e.read().decode(errors="replace")
            if e.code != 429 and e.code < 500 or versuch == 4:
                raise ApiFehler(e.code, text) from None
        except OSError:
            if versuch == 4:
                raise
        time.sleep(15)


def suche_build(app, version, nummer):
    ende = time.time() + WARTEN
    while True:
        treffer = rufe("GET", "/v1/builds", **{"filter[app]": app, "filter[version]": nummer,
                                               "filter[preReleaseVersion.version]": version})["data"]
        stand = treffer[0]["attributes"]["processingState"] if treffer else "noch nicht sichtbar"
        print(f"Build {version} ({nummer}): {stand}", flush=True)
        if stand == "VALID":
            return treffer[0]["id"]
        if stand in ("FAILED", "INVALID"):
            sys.exit(f"::error::Apple hat den Build abgelehnt ({stand}), Näheres steht in der Mail von Apple")
        if time.time() > ende:
            sys.exit("::error::Apple hat den Build nicht rechtzeitig verarbeitet. Diesen Job später wiederholen.")
        time.sleep(30)


def setze_hinweis(build, fassung):
    hinweis = HINWEIS.format(fassung)
    vorhanden = rufe("GET", f"/v1/builds/{build}/betaBuildLocalizations")["data"]
    for eintrag in vorhanden:
        rufe("PATCH", f"/v1/betaBuildLocalizations/{eintrag['id']}",
             {"type": "betaBuildLocalizations", "id": eintrag["id"], "attributes": {"whatsNew": hinweis}})
    if not vorhanden:
        rufe("POST", "/v1/betaBuildLocalizations",
             {"type": "betaBuildLocalizations", "attributes": {"locale": "de-DE", "whatsNew": hinweis},
              "relationships": {"build": {"data": {"type": "builds", "id": build}}}})


def reiche_ein(build):
    """False, wenn Apple noch einen anderen Build derselben Version prüft."""
    stand = rufe("GET", f"/v1/builds/{build}/buildBetaDetail")["data"]["attributes"]["externalBuildState"]
    print("Stand der Beta-Prüfung:", stand)
    if stand in EINGEREICHT:
        return True
    try:
        rufe("POST", "/v1/betaAppReviewSubmissions",
             {"type": "betaAppReviewSubmissions", "relationships": {"build": {"data": {"type": "builds", "id": build}}}})
    except ApiFehler as e:
        if "ANOTHER_BUILD_IN_REVIEW" in e.text:
            return False
        raise
    return True


def gib_intern_frei(app, build, gruppen):
    """Interne Gruppen brauchen keine Prüfung. Mit hasAccessToAllBuilds bekommen sie jeden Build von selbst."""
    if not gruppen:
        gruppen = [rufe("POST", "/v1/betaGroups",
                        {"type": "betaGroups", "attributes": {"name": INTERN, "isInternalGroup": True, "hasAccessToAllBuilds": True},
                         "relationships": {"app": {"data": {"type": "apps", "id": app}}}})["data"]]
        print(f"Interne Gruppe „{INTERN}“ angelegt")
    for g in gruppen:
        name = g["attributes"]["name"]
        if not g["attributes"].get("hasAccessToAllBuilds"):
            rufe("POST", f"/v1/betaGroups/{g['id']}/relationships/builds", [{"type": "builds", "id": build}])
        tester = len(rufe("GET", f"/v1/betaGroups/{g['id']}/betaTesters", limit=200)["data"])
        print(f"Intern freigegeben für „{name}“, Tester: {tester}")
        if not tester:
            print(f"::warning::In der internen Gruppe „{name}“ ist noch niemand. Tester in App Store Connect unter TestFlight hinzufügen.")


def main():
    version, nummer, fassung = sys.argv[1:]
    app, name = os.environ["DIGI_APP_ID"], os.environ["DIGI_GRUPPE"]
    alle = rufe("GET", "/v1/betaGroups", **{"filter[app]": app, "limit": 200})["data"]
    gruppen = [g for g in alle if g["attributes"]["name"] == name and not g["attributes"]["isInternalGroup"]]
    if len(gruppen) != 1:
        sys.exit(f"::error::Externe Testergruppe „{name}“ nicht eindeutig gefunden ({len(gruppen)} Treffer)")
    build = suche_build(app, version, nummer)
    setze_hinweis(build, fassung)
    try:
        gib_intern_frei(app, build, [g for g in alle if g["attributes"]["isInternalGroup"]])
    except ApiFehler as e:  # hält die externe Freigabe nicht auf
        print("::warning::Interne Freigabe fehlgeschlagen:", " ".join(str(e).split()))
    if not reiche_ein(build):
        print("::warning::Apple prüft noch einen früheren Build dieser Version. Den Job „TestFlight freigeben“ nach dessen Freigabe wiederholen.")
        return
    rufe("POST", f"/v1/betaGroups/{gruppen[0]['id']}/relationships/builds", [{"type": "builds", "id": build}])
    print(f"Build {version} ({nummer}) ist der Gruppe „{name}“ zugeordnet. Tester bekommen ihn, sobald Apple ihn freigibt.")


if __name__ == "__main__":
    main()

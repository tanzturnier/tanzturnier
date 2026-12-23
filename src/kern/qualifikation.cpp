#include "qualifikation.h"

#include "kern/fundstellen.h"

#include <algorithm>

namespace tz {

namespace {

std::string zahl(int n)
{
    return std::to_string(n);
}

Schnittoption bewerteEndrunde(int k, int n, int teiler, const Vorrundenergebnis &e,
                              const Schnittrahmen &r, const Rundenregeln &rr)
{
    // 6.7.3/6.5.4.4/6.5.4.5 aus der Regeldatei (runden.endrundePaare, runden.gleichstand).
    const int kEndrunde = rr.endrundePaare;
    const Endrundengleichstand &g = rr.gleichstand;
    auto nachZw = [&](const Schnittrahmen &x) {
        return g.groesstmoeglicheNachZwischenrunden > 0 && x.getanzteZwischenrunden >= g.groesstmoeglicheNachZwischenrunden;
    };
    const std::string sieben = zahl(kEndrunde + 1), grenze = zahl(g.erweiterungBeiVorrundeHoechstens);
    Schnittoption o{k, Rundenziel::Endrunde, Zulaessigkeit::Unzulaessig, {}};
    if (r.auswahlDurchTurnierleiter) {
        if (k >= g.auswahlVon && k <= g.auswahlBis) {
            o.zulaessigkeit = Zulaessigkeit::Zulaessig;
            o.begruendung = "Auswahl durch den Turnierleiter, Endrunde " + zahl(g.auswahlVon) + " bis " + zahl(g.auswahlBis)
                            + " Paare (TSO F I 6.5.4.5)";
        } else {
            o.begruendung = "Endrunde mit mindestens " + zahl(g.auswahlVon) + " und höchstens " + zahl(g.auswahlBis)
                            + " Paaren (TSO F I 6.5.4.5)";
        }
        return o;
    }
    if (n <= kEndrunde) {
        if (k == n) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = "Höchstens sechs Paare am Start: Endrunde mit allen Paaren (TSO F I 6.5.4.4, 6.7.3)";
        } else {
            o.begruendung = "Bei höchstens sechs Paaren tanzen alle die Endrunde (TSO F I 6.5.4.4)";
        }
        return o;
    }
    const bool haelfteAusgesetzt = nachZw(r) || r.gleichstandAmTeilerVorher;
    if (!haelfteAusgesetzt && 2 * (k + r.gesetzteFuerNaechsteRunde) < n) {
        o.begruendung = "Weniger als die Hälfte der " + zahl(n)
                        + " Paare der Runde (TSO F I 6.5.4.1)";
        return o;
    }
    if (teiler > kEndrunde) {
        if (k > kEndrunde + 1) {
            o.begruendung = "Endrunde mit höchstens " + sieben + " Paaren (TSO F I 6.5.4.4)";
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = "Geplant ist eine Zwischenrunde mit " + zahl(teiler)
                            + " Paaren; Endrunde statt Zwischenrunde ist Entscheidung des "
                              "Turnierleiters (D 4.5.1) mit Begründung (" + fundstelle(r.regeln, Fundstelle::Turnierbericht) + ")";
        }
        return o;
    }
    const auto &s = e.moeglicheSchnitte;
    const bool sechsMoeglich = std::find(s.begin(), s.end(), kEndrunde) != s.end();
    const bool siebenMoeglich = std::find(s.begin(), s.end(), kEndrunde + 1) != s.end();
    if (k == kEndrunde) {
        o.zulaessigkeit = Zulaessigkeit::Pflicht;
        o.begruendung = "Endrunde mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)";
    } else if (k < kEndrunde) {
        int bester = 0;
        for (int x : s)
            if (x <= kEndrunde)
                bester = x;
        if (nachZw(r) && !siebenMoeglich && k == bester) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = "Nach der zweiten Zwischenrunde: größtmögliche Endrunde, höchstens "
                            "sechs Paare (TSO F I 6.5.4.4)";
        } else if (sechsMoeglich || siebenMoeglich || nachZw(r)) {
            o.begruendung = "Endrunde grundsätzlich mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)";
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = "Endrunde mit weniger als sechs Paaren bei Gleichstand über Platz 6: "
                            "von TSO F I 6.5.4.4 nicht geregelt, Entscheidung des Turnierleiters "
                            "(D 4.5.2) mit Begründung im Turnierbericht (" + fundstelle(r.regeln, Fundstelle::Turnierbericht) + ")";
        }
    } else if (k == kEndrunde + 1) {
        if (sechsMoeglich) {
            o.begruendung = "Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren "
                            "(TSO F I 6.5.4.4, 6.7.3)";
        } else if (g.erweiterungNachZwischenrunde && r.getanzteZwischenrunden >= 1) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = "Platzgleichheit bis Platz " + sieben + " nach einer Zwischenrunde: Endrunde mit "
                            + sieben + " Paaren (TSO F I 6.5.4.4)";
        } else if (r.paareDerVorrunde <= g.erweiterungBeiVorrundeHoechstens) {
            o.zulaessigkeit = Zulaessigkeit::Zulaessig;
            o.begruendung = "Vorrunde mit höchstens " + zahl(g.erweiterungBeiVorrundeHoechstens) + " Paaren und Platzgleichheit bis Platz " + sieben + ": "
                            "Endrunde mit " + sieben + " Paaren kann sofort folgen (TSO F I 6.5.4.4)";
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = "Platzgleichheit bis Platz " + sieben + " nach einer Vorrunde mit mehr als " + grenze + " "
                            "Paaren: von TSO F I 6.5.4.4 nicht geregelt, Entscheidung des "
                            "Turnierleiters (D 4.5.2) mit Begründung (" + fundstelle(r.regeln, Fundstelle::Turnierbericht) + ")";
        }
    } else {
        o.begruendung = "Endrunde mit höchstens " + sieben + " Paaren (TSO F I 6.5.4.4)";
    }
    return o;
}

Schnittoption bewerteZwischenrunde(int k, int n, int teiler, const Vorrundenergebnis &e,
                                   const Schnittrahmen &r, int maxZw, const Rundenregeln &rr)
{
    const int kEndrunde = rr.endrundePaare;
    const Endrundengleichstand &g = rr.gleichstand;
    auto nachZw = [&](const Schnittrahmen &x) {
        return g.groesstmoeglicheNachZwischenrunden > 0 && x.getanzteZwischenrunden >= g.groesstmoeglicheNachZwischenrunden;
    };
    const std::string sieben = zahl(kEndrunde + 1), grenze = zahl(g.erweiterungBeiVorrundeHoechstens);
    Schnittoption o{k, Rundenziel::Zwischenrunde, Zulaessigkeit::Unzulaessig, {}};
    if (r.getanzteZwischenrunden >= maxZw) {
        o.begruendung = "Höchstens " + zahl(maxZw) + " Zwischenrunden bei " + zahl(r.paareImTurnier > 0 ? r.paareImTurnier : r.paareDerVorrunde)
                        + " Paaren (TSO F I 6.5.1.1)";
        return o;
    }
    if (r.auswahlDurchTurnierleiter) {
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = "Auswahl für Zwischenrunden durch den Turnierleiter (TSO F I 6.5.4.5)";
        return o;
    }
    if (!r.gleichstandAmTeilerVorher && 2 * (k + r.gesetzteFuerNaechsteRunde) < n) {
        o.begruendung = "Weniger als die Hälfte der " + zahl(n) + " Paare der Runde (TSO F I 6.5.4.1)";
        return o;
    }
    if (teiler > kEndrunde) {
        // Geplant ist eine Zwischenrunde: 6.5.4.3 – alle Gleichstehenden am Teiler weiter.
        int regel = n;
        for (int x : e.moeglicheSchnitte)
            if (x >= teiler) {
                regel = x;
                break;
            }
        if (k == regel) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = k > teiler ? "Platzgleichheit am Teiler " + zahl(teiler)
                                             + ": alle platzgleichen Paare sind qualifiziert (TSO F I 6.5.4.3)"
                                       : "Teiler " + zahl(teiler) + " ohne Platzgleichheit (TSO F I 6.5.4.6, 6.7.3)";
        } else if (k < teiler) {
            o.begruendung = "Unter dem Teiler " + zahl(teiler)
                            + ": die Wertungsrichter haben so viele Paare ermittelt (TSO F I 6.7.3), "
                              "Platzgleiche am Teiler sind qualifiziert (TSO F I 6.5.4.3)";
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = "Mehr Paare als nach TSO F I 6.5.4.3 nötig: Entscheidung des Turnierleiters "
                            "über die Paarzahl (D 4.5.2) mit Begründung (" + fundstelle(r.regeln, Fundstelle::Turnierbericht) + ")";
        }
        return o;
    }
    // Geplant war die Endrunde.
    const auto &s = e.moeglicheSchnitte;
    const bool sechsMoeglich = std::find(s.begin(), s.end(), kEndrunde) != s.end();
    const bool siebenMoeglich = std::find(s.begin(), s.end(), kEndrunde + 1) != s.end();
    if (sechsMoeglich) {
        o.begruendung = "Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren "
                        "(TSO F I 6.5.4.4, 6.7.3)";
    } else if (siebenMoeglich && k > kEndrunde + 1) {
        o.begruendung = "Platzgleichheit nur bis Platz " + sieben + ": keine größere Zwischenrunde "
                        "(TSO F I 6.5.4.4)";
    } else if (nachZw(r)) {
        o.begruendung = "Nach der zweiten Zwischenrunde folgt die Endrunde mit höchstens sechs "
                        "Paaren (TSO F I 6.5.4.4)";
    } else if (r.getanzteZwischenrunden == 0 && r.paareDerVorrunde <= g.erweiterungBeiVorrundeHoechstens
               && k == kEndrunde + 1) {
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = "Vorrunde mit höchstens " + grenze + " Paaren, Platzgleichheit bis Platz " + sieben + ": statt der "
                        "Endrunde mit " + sieben + " Paaren auch eine Zwischenrunde (TSO F I 6.5.4.4, „kann“)";
    } else if (k == kEndrunde + 1) {
        o.begruendung = "Platzgleichheit bis Platz " + sieben + " nach einer Zwischenrunde: Endrunde mit " + sieben + " "
                        "Paaren ist Pflicht (TSO F I 6.5.4.4)";
    } else if (r.getanzteZwischenrunden == 0
               && std::find(g.zwischenrundeBeiVorrunde.begin(), g.zwischenrundeBeiVorrunde.end(), r.paareDerVorrunde)
                      != g.zwischenrundeBeiVorrunde.end()) {
        // Pflicht ist die Rundenart; die Paarzahl („sinnvoll 9 oder 10“) nicht.
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = "Vorrunde mit 11 oder 12 Paaren, Platzgleichheit bis Platz 8 oder weiter: "
                        "Zwischenrunde ist Pflicht, sinnvoll 9 oder 10 Paare (TSO F I 6.5.4.4)";
    } else {
        o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
        o.begruendung = "Platzgleichheit bis Platz 8 oder weiter in dieser Lage von TSO F I 6.5.4.4 "
                        "nicht geregelt: Entscheidung des Turnierleiters (D 4.5.1/4.5.2) mit "
                        "Begründung (" + fundstelle(r.regeln, Fundstelle::Turnierbericht) + ")";
    }
    return o;
}

} // namespace

Vorrundenergebnis ergebnisAusKreuzsummen(const std::vector<int> &summen, int gewuenscht)
{
    // Ein „Tanz“, je Starter so viele Einsen wie Kreuze.
    std::vector<std::vector<std::vector<int>>> kreuze(1);
    for (int s : summen)
        kreuze[0].push_back(std::vector<int>(static_cast<std::size_t>(std::max(0, s)), 1));
    return werteVorrunde(kreuze, gewuenscht);
}

int hoechstzahlZwischenrunden(int paare, const Regelwerk &regeln)
{
    int h = 0;
    for (const Zwischenrundengrenze &z : regeln.regeln.runden.zwischenrundenHoechstens) // aufsteigend nach abPaare
        if (paare >= z.abPaare)
            h = z.hoechstens;
    return h;
}

Schnittanalyse analysiereSchnitte(const Vorrundenergebnis &e, int teiler, const Schnittrahmen &r,
                                  const Regelwerk &regeln)
{
    const Rundenregeln &rr = regeln.regeln.runden;
    const int kEndrunde = rr.endrundePaare;
    Schnittanalyse a;
    Rundenlage lage;
    lage.paareDerVorrunde = r.paareDerVorrunde;
    lage.getanzteZwischenrunden = r.getanzteZwischenrunden;
    lage.meisterschaftsplaetze = r.meisterschaftsplaetze;
    a.basis = bestimmeNaechsteRunde(e, teiler, lage, regeln);
    a.maxZwischenrunden = hoechstzahlZwischenrunden(r.paareImTurnier > 0 ? r.paareImTurnier : r.paareDerVorrunde, regeln);
    const int n = static_cast<int>(e.reihenfolge.size());
    for (int k : e.moeglicheSchnitte) {
        if (k <= kEndrunde + 1)
            a.optionen.push_back(bewerteEndrunde(k, n, teiler, e, r, rr));
        if (k > kEndrunde && n > kEndrunde)
            a.optionen.push_back(bewerteZwischenrunde(k, n, teiler, e, r, a.maxZwischenrunden, rr));
    }

    // Vorschlag: der Regelfall aus rundenablauf, sofern er hier nicht unzulässig ist;
    // sonst die einzige Pflicht-Option.
    if (a.basis.entscheidung != Entscheidung::Turnierleitung) {
        const int k = static_cast<int>(a.basis.starter.size());
        const Rundenziel z = a.basis.entscheidung == Entscheidung::Endrunde ? Rundenziel::Endrunde
                                                                             : Rundenziel::Zwischenrunde;
        for (std::size_t i = 0; i < a.optionen.size(); ++i)
            if (a.optionen[i].paare == k && a.optionen[i].ziel == z
                && a.optionen[i].zulaessigkeit != Zulaessigkeit::Unzulaessig)
                a.vorschlag = static_cast<int>(i);
    }
    if (a.vorschlag < 0) {
        int pflicht = -1, zahlPflicht = 0;
        for (std::size_t i = 0; i < a.optionen.size(); ++i)
            if (a.optionen[i].zulaessigkeit == Zulaessigkeit::Pflicht) {
                pflicht = static_cast<int>(i);
                ++zahlPflicht;
            }
        if (zahlPflicht == 1)
            a.vorschlag = pflicht;
    }
    return a;
}

std::vector<std::string> pruefeSchnittwahl(const Schnittanalyse &a, int paare, Rundenziel ziel)
{
    std::vector<std::string> gruende;
    const Schnittoption *gewaehlt = nullptr;
    for (const auto &o : a.optionen)
        if (o.paare == paare && o.ziel == ziel)
            gewaehlt = &o;
    if (!gewaehlt) {
        bool schnittMoeglich = false;
        for (const auto &o : a.optionen)
            schnittMoeglich = schnittMoeglich || o.paare == paare;
        gruende.push_back(schnittMoeglich
                              ? "Diese Rundenart ist bei " + zahl(paare) + " Paaren nicht vorgesehen"
                              : "Bei " + zahl(paare)
                                    + " Paaren trennt der Schnitt Paare mit gleicher Kreuzzahl "
                                      "(TSO F I 6.5.4.3)");
        return gruende;
    }
    if (gewaehlt->zulaessigkeit == Zulaessigkeit::Unzulaessig) {
        gruende.push_back(gewaehlt->begruendung);
        return gruende;
    }
    if (gewaehlt->zulaessigkeit == Zulaessigkeit::Turnierleitung) {
        gruende.push_back("Hinweis: " + gewaehlt->begruendung);
        return gruende;
    }
    for (const auto &o : a.optionen)
        if (o.zulaessigkeit == Zulaessigkeit::Pflicht && &o != gewaehlt) {
            gruende.push_back("Vorgeschrieben ist " + std::string(o.ziel == Rundenziel::Endrunde ? "eine Endrunde" : "eine Zwischenrunde")
                              + " mit " + zahl(o.paare) + " Paaren: " + o.begruendung);
            return gruende;
        }
    return gruende;
}

} // namespace tz

#include "qualifikation.h"
#include "kern/satz.h"

#include "kern/fundstellen.h"

#include <algorithm>

namespace tz {

namespace {

std::string zahl(int n)
{
    return std::to_string(n);
}

// Kein Schnitt führt zu einer Endrunde mit mindestpaare bis endrundePaare + 1 Paaren.
bool ohneEndrunde(const Vorrundenergebnis &e, const Rundenregeln &rr)
{
    return std::none_of(e.moeglicheSchnitte.begin(), e.moeglicheSchnitte.end(),
                        [&](int x) { return x >= rr.mindestpaare && x <= rr.endrundePaare + 1; });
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
        if (k == n && n >= rr.mindestpaare && n < g.auswahlVon) { // nach Ausfällen sind nicht mehr da
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Es sind nur noch %1 Paare da, F I 6.5.4.5 nennt mindestens %2: Endrunde mit allen nach Entscheidung des "
                                 "Turnierleiters (D 4.5.2) mit Begründung (%3)",
                                 zahl(n), zahl(g.auswahlVon), fundstelle(r.regeln, Fundstelle::Turnierbericht));
        } else if (k >= g.auswahlVon && k <= g.auswahlBis) {
            o.zulaessigkeit = Zulaessigkeit::Zulaessig;
            o.begruendung = satz("Auswahl durch den Turnierleiter, Endrunde %1 bis %2 Paare (TSO F I 6.5.4.5)",
                                 zahl(g.auswahlVon), zahl(g.auswahlBis));
        } else {
            o.begruendung = satz("Endrunde mit mindestens %1 und höchstens %2 Paaren (TSO F I 6.5.4.5)", zahl(g.auswahlVon),
                                 zahl(g.auswahlBis));
        }
        return o;
    }
    if (n <= kEndrunde) {
        if (k == n) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = satz("Höchstens sechs Paare am Start: Endrunde mit allen Paaren (TSO F I 6.5.4.4, 6.7.3)");
        } else {
            o.begruendung = satz("Bei höchstens sechs Paaren tanzen alle die Endrunde (TSO F I 6.5.4.4)");
        }
        return o;
    }
    if (k < rr.mindestpaare) {
        o.begruendung = satz("Eine Endrunde braucht mindestens %1 Paare (TSO F I 6.5.1.1)", zahl(rr.mindestpaare));
        return o;
    }
    const bool haelfteAusgesetzt = nachZw(r) || r.gleichstandAmTeilerVorher;
    if (r.gesetzteFuerNaechsteRunde > 0) {
        o.begruendung = satz("In die nächste Runde steigen Sternchenpaare ein, sie ist eine Zwischenrunde (TSO F I 4.2.4.1)");
        return o;
    }
    if (!haelfteAusgesetzt && 2 * (k + r.gesetzteFuerNaechsteRunde) < n) {
        o.begruendung = satz("Weniger als die Hälfte der %1 Paare der Runde (TSO F I 6.5.4.1)", zahl(n));
        return o;
    }
    if (teiler > kEndrunde) {
        if (k > kEndrunde + 1) {
            o.begruendung = satz("Endrunde mit höchstens %1 Paaren (TSO F I 6.5.4.4)", sieben);
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Geplant ist eine Zwischenrunde mit %1 Paaren; Endrunde statt Zwischenrunde ist Entscheidung "
                                 "des Turnierleiters (D 4.5.1) mit Begründung (%2)",
                                 zahl(teiler), fundstelle(r.regeln, Fundstelle::Turnierbericht));
        }
        return o;
    }
    const auto &s = e.moeglicheSchnitte;
    const bool sechsMoeglich = std::find(s.begin(), s.end(), kEndrunde) != s.end();
    const bool siebenMoeglich = std::find(s.begin(), s.end(), kEndrunde + 1) != s.end();
    if (k == kEndrunde) {
        o.zulaessigkeit = Zulaessigkeit::Pflicht;
        o.begruendung = satz("Endrunde mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)");
    } else if (k < kEndrunde) {
        int bester = 0;
        for (int x : s)
            if (x <= kEndrunde)
                bester = x;
        if (nachZw(r) && !siebenMoeglich && k == bester) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung
                = satz("Nach der zweiten Zwischenrunde: größtmögliche Endrunde, höchstens sechs Paare (TSO F I 6.5.4.4)");
        } else if (sechsMoeglich || siebenMoeglich || nachZw(r)) {
            o.begruendung = satz("Endrunde grundsätzlich mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)");
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Endrunde mit weniger als sechs Paaren bei Gleichstand über Platz 6: von TSO F I 6.5.4.4 nicht "
                                 "geregelt, Entscheidung des Turnierleiters (D 4.5.2) mit Begründung im Turnierbericht (%1)",
                                 fundstelle(r.regeln, Fundstelle::Turnierbericht));
        }
    } else if (k == kEndrunde + 1) {
        if (sechsMoeglich) {
            o.begruendung = satz("Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren (TSO F I 6.5.4.4, 6.7.3)");
        } else if (g.erweiterungNachZwischenrunde && r.getanzteZwischenrunden >= 1) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung
                = satz("Platzgleichheit bis Platz %1 nach einer Zwischenrunde: Endrunde mit %2 Paaren (TSO F I 6.5.4.4)", sieben,
                       sieben);
        } else if (r.paareDerVorrunde <= g.erweiterungBeiVorrundeHoechstens) {
            o.zulaessigkeit = Zulaessigkeit::Zulaessig;
            o.begruendung = satz("Vorrunde mit höchstens %1 Paaren und Platzgleichheit bis Platz %2: Endrunde mit %3 Paaren kann "
                                 "sofort folgen (TSO F I 6.5.4.4)",
                                 zahl(g.erweiterungBeiVorrundeHoechstens), sieben, sieben);
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Platzgleichheit bis Platz %1 nach einer Vorrunde mit mehr als %2 Paaren: von TSO F I 6.5.4.4 "
                                 "nicht geregelt, Entscheidung des Turnierleiters (D 4.5.2) mit Begründung (%3)",
                                 sieben, grenze, fundstelle(r.regeln, Fundstelle::Turnierbericht));
        }
    } else {
        o.begruendung = satz("Endrunde mit höchstens %1 Paaren (TSO F I 6.5.4.4)", sieben);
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
    // Mit Einsteigern (Sternchen) folgt immer eine Zwischenrunde, auch bei kleiner Kreuzvorgabe (STERN-5).
    const bool zwGeplant = teiler > kEndrunde || r.gesetzteFuerNaechsteRunde > 0;
    Schnittoption o{k, Rundenziel::Zwischenrunde, Zulaessigkeit::Unzulaessig, {}};
    // Nach der zweiten Zwischenrunde lässt kein Schnitt eine Endrunde zu (6.5.4.4): Die TSO sagt nicht, wie es weitergeht.
    if (!r.auswahlDurchTurnierleiter && !zwGeplant && nachZw(r) && ohneEndrunde(e, rr)) {
        o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
        o.begruendung = satz("Der Gleichstand lässt keine Endrunde mit zwei bis sechs Paaren zu; das regelt TSO F I 6.5.4.4 nicht: weitere "
                             "Zwischenrunde nach Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%1)",
                             fundstelle(r.regeln, Fundstelle::Turnierbericht));
        return o;
    }
    if (r.getanzteZwischenrunden >= maxZw) {
        const auto *grenze2 = rr.rundengrenze(r.turnierart);
        if (grenze2 && maxZw == grenze2->runden - 2) {
            o.begruendung = satz("%1: höchstens %2 Runden (TSO %3)", r.turnierart, zahl(grenze2->runden), grenze2->fundstelle);
            return o;
        }
        o.begruendung = satz("Höchstens %1 Zwischenrunden bei %2 Paaren (TSO F I 6.5.1.1)", zahl(maxZw),
                             zahl(r.paareImTurnier > 0 ? r.paareImTurnier : r.paareDerVorrunde));
        return o;
    }
    if (r.auswahlDurchTurnierleiter) {
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = satz("Auswahl für Zwischenrunden durch den Turnierleiter (TSO F I 6.5.4.5)");
        return o;
    }
    if (!r.gleichstandAmTeilerVorher && 2 * (k + r.gesetzteFuerNaechsteRunde) < n) {
        o.begruendung = satz("Weniger als die Hälfte der %1 Paare der Runde (TSO F I 6.5.4.1)", zahl(n));
        return o;
    }
    if (zwGeplant) {
        // Geplant ist eine Zwischenrunde: 6.5.4.3 – alle Gleichstehenden am Teiler weiter.
        int regel = n;
        for (int x : e.moeglicheSchnitte)
            if (x >= teiler) {
                regel = x;
                break;
            }
        if (k == regel) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung
                = k > teiler ? satz("Platzgleichheit am Teiler %1: alle platzgleichen Paare sind qualifiziert (TSO F I 6.5.4.3)",
                                    zahl(teiler))
                             : satz("Teiler %1 ohne Platzgleichheit (TSO F I 6.5.4.6, 6.7.3)", zahl(teiler));
        } else if (k < teiler) {
            o.begruendung = satz("Unter dem Teiler %1: die Wertungsrichter haben so viele Paare ermittelt (TSO F I 6.7.3), "
                                 "Platzgleiche am Teiler sind qualifiziert (TSO F I 6.5.4.3)",
                                 zahl(teiler));
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Mehr Paare als nach TSO F I 6.5.4.3 nötig: Entscheidung des Turnierleiters über die Paarzahl "
                                 "(D 4.5.2) mit Begründung (%1)",
                                 fundstelle(r.regeln, Fundstelle::Turnierbericht));
        }
        return o;
    }
    // Geplant war die Endrunde.
    const auto &s = e.moeglicheSchnitte;
    const bool sechsMoeglich = std::find(s.begin(), s.end(), kEndrunde) != s.end();
    const bool siebenMoeglich = std::find(s.begin(), s.end(), kEndrunde + 1) != s.end();
    if (sechsMoeglich) {
        o.begruendung = satz("Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren (TSO F I 6.5.4.4, 6.7.3)");
    } else if (siebenMoeglich && k > kEndrunde + 1) {
        o.begruendung = satz("Platzgleichheit nur bis Platz %1: keine größere Zwischenrunde (TSO F I 6.5.4.4)", sieben);
    } else if (nachZw(r)) {
        o.begruendung = satz("Nach der zweiten Zwischenrunde folgt die Endrunde mit höchstens sechs Paaren (TSO F I 6.5.4.4)");
    } else if (r.getanzteZwischenrunden == 0 && r.paareDerVorrunde <= g.erweiterungBeiVorrundeHoechstens
               && k == kEndrunde + 1) {
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = satz("Vorrunde mit höchstens %1 Paaren, Platzgleichheit bis Platz %2: statt der Endrunde mit %3 Paaren "
                             "auch eine Zwischenrunde (TSO F I 6.5.4.4, „kann“)",
                             grenze, sieben, sieben);
    } else if (k == kEndrunde + 1) {
        o.begruendung
            = satz("Platzgleichheit bis Platz %1 nach einer Zwischenrunde: Endrunde mit %2 Paaren ist Pflicht (TSO F I 6.5.4.4)",
                   sieben, sieben);
    } else if (r.getanzteZwischenrunden == 0
               && std::find(g.zwischenrundeBeiVorrunde.begin(), g.zwischenrundeBeiVorrunde.end(), r.paareDerVorrunde)
                      != g.zwischenrundeBeiVorrunde.end()) {
        // Pflicht ist die Rundenart; die Paarzahl („sinnvoll 9 oder 10“) nicht.
        o.zulaessigkeit = Zulaessigkeit::Zulaessig;
        o.begruendung = satz("Vorrunde mit 11 oder 12 Paaren, Platzgleichheit bis Platz 8 oder weiter: Zwischenrunde ist "
                             "Pflicht, sinnvoll 9 oder 10 Paare (TSO F I 6.5.4.4)");
    } else {
        o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
        o.begruendung = satz("Platzgleichheit bis Platz 8 oder weiter in dieser Lage von TSO F I 6.5.4.4 nicht geregelt: "
                             "Entscheidung des Turnierleiters (D 4.5.1/4.5.2) mit Begründung (%1)",
                             fundstelle(r.regeln, Fundstelle::Turnierbericht));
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

int hoechstzahlZwischenrunden(int paare, const Regelwerk &regeln, const std::string &turnierart)
{
    int h = 0;
    for (const Zwischenrundengrenze &z : regeln.regeln.runden.zwischenrundenHoechstens) // aufsteigend nach abPaare
        if (paare >= z.abPaare)
            h = z.hoechstens;
    if (const auto *g = regeln.regeln.runden.rundengrenze(turnierart))
        h = std::min(h, g->runden - 2); // ohne Vorrunde und Endrunde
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
    lage.gesetzteSteigenEin = r.gesetzteFuerNaechsteRunde > 0;
    a.basis = bestimmeNaechsteRunde(e, teiler, lage, regeln);
    a.maxZwischenrunden = hoechstzahlZwischenrunden(r.paareImTurnier > 0 ? r.paareImTurnier : r.paareDerVorrunde, regeln, r.turnierart);
    const int n = static_cast<int>(e.reihenfolge.size()) - e.abwesend;
    for (int k : e.moeglicheSchnitte) {
        if (k <= kEndrunde + 1)
            a.optionen.push_back(bewerteEndrunde(k, n, teiler, e, r, rr));
        if ((k > kEndrunde && n > kEndrunde) || r.gesetzteFuerNaechsteRunde > 0)
            a.optionen.push_back(bewerteZwischenrunde(k, n, teiler, e, r, a.maxZwischenrunden, rr));
    }

    // Lässt die Regel gar keine Zahl zu (Einladungsturnier mit freier Auswahl, Höchstzahl der Runden erreicht), entscheidet
    // die Turnierleitung vor Ort über eine weitere Zwischenrunde, wie beim offenen Turnier oben. Sonst stünde das Turnier.
    if (!a.optionen.empty()
        && std::all_of(a.optionen.begin(), a.optionen.end(), [](const Schnittoption &o) { return o.zulaessigkeit == Zulaessigkeit::Unzulaessig; }))
        for (Schnittoption &o : a.optionen)
            if (o.ziel == Rundenziel::Zwischenrunde) {
                o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
                o.begruendung = !r.gleichstandAmTeilerVorher && 2 * (teiler + r.gesetzteFuerNaechsteRunde) < n
                                    ? satz("Die Kreuzvorgabe %1 liegt unter der Hälfte der %2 Paare (TSO F I 6.5.4.1), deshalb ist keine Zahl möglich: "
                                           "weitere Zwischenrunde nach Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%3)",
                                           teiler, n, fundstelle(r.regeln, Fundstelle::Turnierbericht))
                                    : satz("Nach der Regel ist wegen des Gleichstands keine Zahl möglich: weitere Zwischenrunde nach "
                                           "Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%1)",
                                           fundstelle(r.regeln, Fundstelle::Turnierbericht));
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

std::vector<std::string> pruefeSchnittwahl(const Schnittanalyse &a, int paare, Rundenziel ziel, bool *nurHinweis)
{
    if (nurHinweis)
        *nurHinweis = false;
    std::vector<std::string> gruende;
    const Schnittoption *gewaehlt = nullptr;
    for (const auto &o : a.optionen)
        if (o.paare == paare && o.ziel == ziel)
            gewaehlt = &o;
    if (!gewaehlt) {
        bool schnittMoeglich = false;
        for (const auto &o : a.optionen)
            schnittMoeglich = schnittMoeglich || o.paare == paare;
        gruende.push_back(
            // Die Zahl trennt niemanden, das Regelwerk lässt sie nur nicht zu (WDSF: mehr als in die Endrunde passen).
            !schnittMoeglich && std::find(a.basis.moeglicheSchnitte.begin(), a.basis.moeglicheSchnitte.end(), paare) != a.basis.moeglicheSchnitte.end()
                ? satz("Diese Paarzahl ist nach dem Regelwerk nicht zulässig.")
            : schnittMoeglich
                ? satz("Diese Rundenart ist bei %1 Paaren nicht vorgesehen", zahl(paare))
                : satz("Bei %1 Paaren trennt der Schnitt Paare mit gleicher Kreuzzahl (TSO F I 6.5.4.3)", zahl(paare)));
        return gruende;
    }
    if (gewaehlt->zulaessigkeit == Zulaessigkeit::Unzulaessig) {
        gruende.push_back(gewaehlt->begruendung);
        return gruende;
    }
    if (gewaehlt->zulaessigkeit == Zulaessigkeit::Turnierleitung) {
        if (nurHinweis)
            *nurHinweis = true;
        gruende.push_back(satz("Hinweis: %1", gewaehlt->begruendung));
        return gruende;
    }
    for (const auto &o : a.optionen)
        if (o.zulaessigkeit == Zulaessigkeit::Pflicht && &o != gewaehlt) {
            gruende.push_back(
                satz("Vorgeschrieben ist %1 mit %2 Paaren: %3",
                     std::string(o.ziel == Rundenziel::Endrunde ? satz("eine Endrunde") : satz("eine Zwischenrunde")),
                     zahl(o.paare), o.begruendung));
            return gruende;
        }
    return gruende;
}

} // namespace tz

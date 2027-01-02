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

// Bewertet die Schnitte einer Runde nach der TSO (6.7.3/6.5.4.4/6.5.4.5); Zahlen aus der Regeldatei
// (runden.endrundePaare, runden.gleichstand).
class Schnittbewertung
{
public:
    Schnittbewertung(const Vorrundenergebnis &e, int teiler, const Schnittrahmen &r, int maxZw, const Rundenregeln &rr)
        : m_e(e), m_r(r), m_rr(rr), m_g(rr.gleichstand), m_n(static_cast<int>(e.reihenfolge.size()) - e.abwesend), m_teiler(teiler), m_maxZw(maxZw),
          m_endrunde(rr.endrundePaare), m_sieben(zahl(rr.endrundePaare + 1)), m_grenze(zahl(m_g.erweiterungBeiVorrundeHoechstens)),
          m_nachZw(m_g.groesstmoeglicheNachZwischenrunden > 0 && r.getanzteZwischenrunden >= m_g.groesstmoeglicheNachZwischenrunden),
          m_sechsMoeglich(moeglich(m_endrunde)), m_siebenMoeglich(moeglich(m_endrunde + 1))
    {
    }

    Schnittoption endrunde(int k) const
    {
        const Urteil u = endrundenurteil(k);
        return {k, Rundenziel::Endrunde, u.zulaessigkeit, u.begruendung};
    }

    Schnittoption zwischenrunde(int k) const
    {
        const Urteil u = zwischenrundenurteil(k);
        return {k, Rundenziel::Zwischenrunde, u.zulaessigkeit, u.begruendung};
    }

private:
    using Z = Zulaessigkeit;
    struct Urteil {
        Zulaessigkeit zulaessigkeit;
        std::string begruendung;
    };

    bool moeglich(int k) const { return std::find(m_e.moeglicheSchnitte.begin(), m_e.moeglicheSchnitte.end(), k) != m_e.moeglicheSchnitte.end(); }
    std::string bericht() const { return fundstelle(m_r.regeln, Fundstelle::Turnierbericht); }

    Urteil endrundenurteil(int k) const
    {
        if (m_r.auswahlDurchTurnierleiter)
            return freieAuswahl(k);
        if (m_n <= m_endrunde)
            return k == m_n ? Urteil{Z::Pflicht, satz("Höchstens sechs Paare am Start: Endrunde mit allen Paaren (TSO F I 6.5.4.4, 6.7.3)")}
                            : Urteil{Z::Unzulaessig, satz("Bei höchstens sechs Paaren tanzen alle die Endrunde (TSO F I 6.5.4.4)")};
        if (k < m_rr.mindestpaare)
            return {Z::Unzulaessig, satz("Eine Endrunde braucht mindestens %1 Paare (TSO F I 6.5.1.1)", zahl(m_rr.mindestpaare))};
        if (m_r.gesetzteFuerNaechsteRunde > 0)
            return {Z::Unzulaessig, satz("In die nächste Runde steigen Sternchenpaare ein, sie ist eine Zwischenrunde (TSO F I 4.2.4.1)")};
        const bool haelfteAusgesetzt = m_nachZw || m_r.gleichstandAmTeilerVorher;
        if (!haelfteAusgesetzt && 2 * (k + m_r.gesetzteFuerNaechsteRunde) < m_n)
            return {Z::Unzulaessig, satz("Weniger als die Hälfte der %1 Paare der Runde (TSO F I 6.5.4.1)", zahl(m_n))};
        if (k > m_endrunde + 1)
            return {Z::Unzulaessig, satz("Endrunde mit höchstens %1 Paaren (TSO F I 6.5.4.4)", m_sieben)};
        if (m_teiler > m_endrunde)
            return {Z::Turnierleitung, satz("Geplant ist eine Zwischenrunde mit %1 Paaren; Endrunde statt Zwischenrunde ist Entscheidung "
                                            "des Turnierleiters (D 4.5.1) mit Begründung (%2)",
                                            zahl(m_teiler), bericht())};
        if (k == m_endrunde)
            return {Z::Pflicht, satz("Endrunde mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)")};
        return k < m_endrunde ? kleineEndrunde(k) : erweiterteEndrunde();
    }

    Urteil freieAuswahl(int k) const
    {
        if (k == m_n && m_n >= m_rr.mindestpaare && m_n < m_g.auswahlVon) // nach Ausfällen sind nicht mehr da
            return {Z::Turnierleitung, satz("Es sind nur noch %1 Paare da, F I 6.5.4.5 nennt mindestens %2: Endrunde mit allen nach Entscheidung des "
                                            "Turnierleiters (D 4.5.2) mit Begründung (%3)",
                                            zahl(m_n), zahl(m_g.auswahlVon), bericht())};
        if (k >= m_g.auswahlVon && k <= m_g.auswahlBis)
            return {Z::Zulaessig, satz("Auswahl durch den Turnierleiter, Endrunde %1 bis %2 Paare (TSO F I 6.5.4.5)", zahl(m_g.auswahlVon), zahl(m_g.auswahlBis))};
        return {Z::Unzulaessig, satz("Endrunde mit mindestens %1 und höchstens %2 Paaren (TSO F I 6.5.4.5)", zahl(m_g.auswahlVon), zahl(m_g.auswahlBis))};
    }

    Urteil kleineEndrunde(int k) const
    {
        int bester = 0;
        for (int x : m_e.moeglicheSchnitte)
            if (x <= m_endrunde)
                bester = x;
        if (m_nachZw && !m_siebenMoeglich && k == bester)
            return {Z::Pflicht, satz("Nach der zweiten Zwischenrunde: größtmögliche Endrunde, höchstens sechs Paare (TSO F I 6.5.4.4)")};
        if (m_sechsMoeglich || m_siebenMoeglich || m_nachZw)
            return {Z::Unzulaessig, satz("Endrunde grundsätzlich mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)")};
        return {Z::Turnierleitung, satz("Endrunde mit weniger als sechs Paaren bei Gleichstand über Platz 6: von TSO F I 6.5.4.4 nicht "
                                        "geregelt, Entscheidung des Turnierleiters (D 4.5.2) mit Begründung im Turnierbericht (%1)",
                                        bericht())};
    }

    Urteil erweiterteEndrunde() const // ein Paar mehr
    {
        if (m_sechsMoeglich)
            return {Z::Unzulaessig, satz("Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren (TSO F I 6.5.4.4, 6.7.3)")};
        if (m_g.erweiterungNachZwischenrunde && m_r.getanzteZwischenrunden >= 1)
            return {Z::Pflicht, satz("Platzgleichheit bis Platz %1 nach einer Zwischenrunde: Endrunde mit %2 Paaren (TSO F I 6.5.4.4)", m_sieben, m_sieben)};
        if (m_r.paareDerVorrunde <= m_g.erweiterungBeiVorrundeHoechstens)
            return {Z::Zulaessig, satz("Vorrunde mit höchstens %1 Paaren und Platzgleichheit bis Platz %2: Endrunde mit %3 Paaren kann "
                                       "sofort folgen (TSO F I 6.5.4.4)",
                                       m_grenze, m_sieben, m_sieben)};
        return {Z::Turnierleitung, satz("Platzgleichheit bis Platz %1 nach einer Vorrunde mit mehr als %2 Paaren: von TSO F I 6.5.4.4 "
                                        "nicht geregelt, Entscheidung des Turnierleiters (D 4.5.2) mit Begründung (%3)",
                                        m_sieben, m_grenze, bericht())};
    }

    Urteil zwischenrundenurteil(int k) const
    {
        // Mit Einsteigern (Sternchen) folgt immer eine Zwischenrunde, auch bei kleiner Kreuzvorgabe (STERN-5).
        const bool zwGeplant = m_teiler > m_endrunde || m_r.gesetzteFuerNaechsteRunde > 0;
        // Nach der zweiten Zwischenrunde lässt kein Schnitt eine Endrunde zu (6.5.4.4): Die TSO sagt nicht, wie es weitergeht.
        if (!m_r.auswahlDurchTurnierleiter && !zwGeplant && m_nachZw && ohneEndrunde(m_e, m_rr))
            return {Z::Turnierleitung, satz("Der Gleichstand lässt keine Endrunde mit zwei bis sechs Paaren zu; das regelt TSO F I 6.5.4.4 nicht: weitere "
                                            "Zwischenrunde nach Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%1)",
                                            bericht())};
        if (m_r.getanzteZwischenrunden >= m_maxZw)
            return {Z::Unzulaessig, hoechstzahlErreicht()};
        if (m_r.auswahlDurchTurnierleiter)
            return {Z::Zulaessig, satz("Auswahl für Zwischenrunden durch den Turnierleiter (TSO F I 6.5.4.5)")};
        if (!m_r.gleichstandAmTeilerVorher && 2 * (k + m_r.gesetzteFuerNaechsteRunde) < m_n)
            return {Z::Unzulaessig, satz("Weniger als die Hälfte der %1 Paare der Runde (TSO F I 6.5.4.1)", zahl(m_n))};
        return zwGeplant ? geplanteZwischenrunde(k) : zwischenrundeStattEndrunde(k);
    }

    std::string hoechstzahlErreicht() const
    {
        const auto *grenze = m_rr.rundengrenze(m_r.turnierart);
        if (grenze && m_maxZw == grenze->runden - 2)
            return satz("%1: höchstens %2 Runden (TSO %3)", m_r.turnierart, zahl(grenze->runden), grenze->fundstelle);
        return satz("Höchstens %1 Zwischenrunden bei %2 Paaren (TSO F I 6.5.1.1)", zahl(m_maxZw),
                    zahl(m_r.paareImTurnier > 0 ? m_r.paareImTurnier : m_r.paareDerVorrunde));
    }

    // 6.5.4.3 – alle Gleichstehenden am Teiler weiter.
    Urteil geplanteZwischenrunde(int k) const
    {
        const auto regel = std::find_if(m_e.moeglicheSchnitte.begin(), m_e.moeglicheSchnitte.end(), [&](int x) { return x >= m_teiler; });
        if (k == (regel == m_e.moeglicheSchnitte.end() ? m_n : *regel))
            return {Z::Pflicht, k > m_teiler ? satz("Platzgleichheit am Teiler %1: alle platzgleichen Paare sind qualifiziert (TSO F I 6.5.4.3)", zahl(m_teiler))
                                             : satz("Teiler %1 ohne Platzgleichheit (TSO F I 6.5.4.6, 6.7.3)", zahl(m_teiler))};
        if (k < m_teiler)
            return {Z::Unzulaessig, satz("Unter dem Teiler %1: die Wertungsrichter haben so viele Paare ermittelt (TSO F I 6.7.3), "
                                         "Platzgleiche am Teiler sind qualifiziert (TSO F I 6.5.4.3)",
                                         zahl(m_teiler))};
        return {Z::Turnierleitung, satz("Mehr Paare als nach TSO F I 6.5.4.3 nötig: Entscheidung des Turnierleiters über die Paarzahl "
                                        "(D 4.5.2) mit Begründung (%1)",
                                        bericht())};
    }

    Urteil zwischenrundeStattEndrunde(int k) const
    {
        if (m_sechsMoeglich)
            return {Z::Unzulaessig, satz("Keine Platzgleichheit auf Platz 6: Endrunde mit sechs Paaren (TSO F I 6.5.4.4, 6.7.3)")};
        if (m_siebenMoeglich && k > m_endrunde + 1)
            return {Z::Unzulaessig, satz("Platzgleichheit nur bis Platz %1: keine größere Zwischenrunde (TSO F I 6.5.4.4)", m_sieben)};
        if (m_nachZw)
            return {Z::Unzulaessig, satz("Nach der zweiten Zwischenrunde folgt die Endrunde mit höchstens sechs Paaren (TSO F I 6.5.4.4)")};
        const bool nachVorrunde = m_r.getanzteZwischenrunden == 0;
        if (k == m_endrunde + 1)
            return nachVorrunde && m_r.paareDerVorrunde <= m_g.erweiterungBeiVorrundeHoechstens
                       ? Urteil{Z::Zulaessig, satz("Vorrunde mit höchstens %1 Paaren, Platzgleichheit bis Platz %2: statt der Endrunde mit %3 Paaren "
                                                   "auch eine Zwischenrunde (TSO F I 6.5.4.4, „kann“)",
                                                   m_grenze, m_sieben, m_sieben)}
                       : Urteil{Z::Unzulaessig, satz("Platzgleichheit bis Platz %1 nach einer Zwischenrunde: Endrunde mit %2 Paaren ist Pflicht (TSO F I 6.5.4.4)",
                                                     m_sieben, m_sieben)};
        // Pflicht ist die Rundenart; die Paarzahl („sinnvoll 9 oder 10“) nicht.
        if (nachVorrunde && std::find(m_g.zwischenrundeBeiVorrunde.begin(), m_g.zwischenrundeBeiVorrunde.end(), m_r.paareDerVorrunde) != m_g.zwischenrundeBeiVorrunde.end())
            return {Z::Zulaessig, satz("Vorrunde mit 11 oder 12 Paaren, Platzgleichheit bis Platz 8 oder weiter: Zwischenrunde ist "
                                       "Pflicht, sinnvoll 9 oder 10 Paare (TSO F I 6.5.4.4)")};
        return {Z::Turnierleitung, satz("Platzgleichheit bis Platz 8 oder weiter in dieser Lage von TSO F I 6.5.4.4 nicht geregelt: "
                                        "Entscheidung des Turnierleiters (D 4.5.1/4.5.2) mit Begründung (%1)",
                                        bericht())};
    }

    const Vorrundenergebnis &m_e;
    const Schnittrahmen &m_r;
    const Rundenregeln &m_rr;
    const Endrundengleichstand &m_g;
    const int m_n; // anwesende Paare der Runde
    const int m_teiler;
    const int m_maxZw;
    const int m_endrunde;
    const std::string m_sieben, m_grenze;
    const bool m_nachZw; // nach so vielen Zwischenrunden gilt die größtmögliche Endrunde
    const bool m_sechsMoeglich, m_siebenMoeglich;
};

// Lässt die Regel gar keine Zahl zu (Einladungsturnier mit freier Auswahl, Höchstzahl der Runden erreicht), entscheidet
// die Turnierleitung vor Ort über eine weitere Zwischenrunde, wie beim offenen Turnier oben. Sonst stünde das Turnier.
void oeffneZwischenrunden(Schnittanalyse &a, int teiler, int n, const Schnittrahmen &r)
{
    for (Schnittoption &o : a.optionen) {
        if (o.ziel != Rundenziel::Zwischenrunde)
            continue;
        o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
        o.begruendung = !r.gleichstandAmTeilerVorher && 2 * (teiler + r.gesetzteFuerNaechsteRunde) < n
                            ? satz("Die Kreuzvorgabe %1 liegt unter der Hälfte der %2 Paare (TSO F I 6.5.4.1), deshalb ist keine Zahl möglich: "
                                   "weitere Zwischenrunde nach Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%3)",
                                   teiler, n, fundstelle(r.regeln, Fundstelle::Turnierbericht))
                            : satz("Nach der Regel ist wegen des Gleichstands keine Zahl möglich: weitere Zwischenrunde nach "
                                   "Entscheidung des Turnierleiters (D 4.5.1) mit Begründung (%1)",
                                   fundstelle(r.regeln, Fundstelle::Turnierbericht));
    }
}

// Der Regelfall aus rundenablauf, sofern er hier nicht unzulässig ist;
// sonst die einzige Pflicht-Option. -1: kein Vorschlag.
int schnittvorschlag(const Schnittanalyse &a)
{
    int vorschlag = -1, pflicht = -1, zahlPflicht = 0;
    const int k = static_cast<int>(a.basis.starter.size());
    const Rundenziel z = a.basis.entscheidung == Entscheidung::Endrunde ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
    for (std::size_t i = 0; i < a.optionen.size(); ++i) {
        const Schnittoption &o = a.optionen[i];
        if (a.basis.entscheidung != Entscheidung::Turnierleitung && o.paare == k && o.ziel == z && o.zulaessigkeit != Zulaessigkeit::Unzulaessig)
            vorschlag = static_cast<int>(i);
        if (o.zulaessigkeit == Zulaessigkeit::Pflicht) {
            pflicht = static_cast<int>(i);
            ++zahlPflicht;
        }
    }
    return vorschlag >= 0 || zahlPflicht != 1 ? vorschlag : pflicht;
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
    const Schnittbewertung bewertung(e, teiler, r, a.maxZwischenrunden, rr);
    for (int k : e.moeglicheSchnitte) {
        if (k <= kEndrunde + 1)
            a.optionen.push_back(bewertung.endrunde(k));
        if ((k > kEndrunde && n > kEndrunde) || r.gesetzteFuerNaechsteRunde > 0)
            a.optionen.push_back(bewertung.zwischenrunde(k));
    }
    if (std::all_of(a.optionen.begin(), a.optionen.end(), [](const Schnittoption &o) { return o.zulaessigkeit == Zulaessigkeit::Unzulaessig; }))
        oeffneZwischenrunden(a, teiler, n, r);
    a.vorschlag = schnittvorschlag(a);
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
        const bool schnittMoeglich = std::any_of(a.optionen.begin(), a.optionen.end(), [&](const Schnittoption &o) { return o.paare == paare; });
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

#include "kern/freigabe.h"

#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/paarsperre.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

static Freigabestand stand(const Turnier &t, bool erstNachAbschluss, Turnierzustand zustand)
{
    Freigabestand s;
    s.zustand = zustand;
    if (t.runden.empty())
        return s;
    s.wartetAufAbschluss = erstNachAbschluss && s.zustand != Turnierzustand::Abgeschlossen;
    s.ergebnisFertig = platzierungAusgewertet(t) && !s.wartetAufAbschluss;
    if (!s.ergebnisFertig) {
        s.laufend = static_cast<int>(t.runden.size()) - 1;
        // Parallele Finals: sonst stünden die Plätze des Kleinen Finales vor der
        // Siegerehrung draußen.
        while (s.laufend > 0 && istPlatzierungsrunde(t.runden.back())
               && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(s.laufend) - 1]))
            --s.laufend;
    }
    return s;
}

Freigabestand freigabestand(const Turnier &t, bool erstNachAbschluss) { return stand(t, erstNachAbschluss, turnierstand(t).zustand); }

Freigabestand freigabestandNachAbschluss(const Turnier &t)
{
    const Turnierzustand z = turnierstand(t).zustand;
    const bool nurGewertet = z == Turnierzustand::Abgeschlossen && t.ablauf.zustand != Ablaufzustand::Abgeschlossen;
    return stand(t, true, nurGewertet ? Turnierzustand::Laeuft : z);
}

bool rundeEntschieden(const Turnier &t, const Freigabestand &s, int ri)
{
    return ri + 1 < static_cast<int>(t.runden.size()) || s.zustand == Turnierzustand::Abgeschlossen;
}

std::vector<int> nochImTurnier(const Turnier &t, int laufend)
{
    std::vector<int> nr;
    for (int i = laufend; i >= 0 && i < static_cast<int>(t.runden.size()); ++i)
        for (int n : t.runden[static_cast<std::size_t>(i)].startnummern)
            if (std::find(nr.begin(), nr.end(), n) == nr.end())
                nr.push_back(n);
    for (int n : direktQualifizierte(t, static_cast<int>(t.runden.size()) - 1)) // warten auf das Ende der Hoffnungsrunde
        if (std::find(nr.begin(), nr.end(), n) == nr.end())
            nr.push_back(n);
    return nr;
}

namespace {

// Plätze wie in der Endrundenanzeige (AJS: geteilter Platz als Mittelwert); falsch = nicht auswertbar.
bool nimmPlatzierungsrunde(Rundenteilnahme &x, const Turnier &t, const Runde &r)
{
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    if (!e.auswertbar)
        return false;
    x.endrunde = true;
    for (std::size_t s = 0; s < e.ergebnis.plaetze.size(); ++s)
        if (!nieGestartet(t, r.startnummern[s])) {
            x.startnummern.push_back(r.startnummern[s]);
            x.endplaetze.push_back(e.ergebnis.plaetze[s].platz);
        }
    return true;
}

// Auswahlrunde: Rangschlüssel aus dem Baustein der Runde (kern/verfahren.h),
// Kreuzsumme bzw. AJS-Gesamtpunkte statt Kreuze (Annahme AJS-A9); falsch = nicht auswertbar.
bool nimmAuswahlrunde(Rundenteilnahme &x, const Turnier &t, const Runde &r)
{
    const Rundenergebnis e = werteRunde(t, r);
    if (!e.auswertbar)
        return false;
    x.richtung = e.richtung;
    const std::map<int, int> feinrang = feinrangDerRunde(t, r);
    for (std::size_t s = 0; s < e.starter.size(); ++s) { // Rückzug/DQ hinten wie im Gesamtergebnis
        if (nieGestartet(t, r.startnummern[s]))
            continue;
        x.startnummern.push_back(r.startnummern[s]);
        if (e.starter[s].letzter)
            x.letzte.push_back(r.startnummern[s]);
        x.rangschluessel.push_back(e.starter[s].letzter ? hintersterSchluessel(e.richtung) : e.starter[s].rangschluessel);
        if (!feinrang.empty()) {
            const auto it = feinrang.find(r.startnummern[s]);
            x.feinrang.push_back(it == feinrang.end() ? 0 : it->second);
        }
    }
    return true;
}

// Die entschiedenen Runden vor `laufend`, danach das Feld, das noch im Turnier ist
std::vector<Rundenteilnahme> teilnahmenBis(const Turnier &t, int laufend)
{
    std::vector<Rundenteilnahme> runden;
    for (int i = 0; i <= laufend && i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        Rundenteilnahme x;
        if (i == laufend) {
            x.startnummern = nochImTurnier(t, laufend);
            x.kreuze.assign(x.startnummern.size(), 0);
            runden.push_back(x);
            break;
        }
        if (!(istPlatzierungsrunde(r) ? nimmPlatzierungsrunde(x, t, r) : nimmAuswahlrunde(x, t, r)))
            break;
        uebernehmePhase(x, t, i); // Platzbereich paralleler Platzierungsphasen (Schritt 3)
        runden.push_back(x);
    }
    return runden;
}

} // namespace

Gesamtergebnis zwischenergebnis(const Turnier &t, int laufend, const Regelwerk &regeln)
{
    if (t.voll)
        return ohneVerborgene(zwischenergebnis(*t.voll, laufend, regeln), t);
    const std::vector<Rundenteilnahme> runden = teilnahmenBis(t, laufend);
    // Eine Disqualifikation in der offenen Runde ist noch nicht angesagt.
    std::vector<int> dq = disqualifizierte(t);
    const std::vector<int> offen = nochImTurnier(t, laufend);
    dq.erase(std::remove_if(dq.begin(), dq.end(), [&](int nr) { return std::find(offen.begin(), offen.end(), nr) != offen.end(); }), dq.end());
    const std::string &dqArt = regeln.regeln.schalter.dqPlatzEndrunde;
    return setzeGesamtergebnis(runden, dq, dqArt != "letzterBleibtLeer" && dqArt != "aufruecken" && annahmen().endrundeDisqualifiziertBleibtLetzter,
                               dqArt == "letzterDerRunde", dqArt == "letzterBleibtLeer", alteDqPlaetze(t));
}

bool rundeFreigegeben(const Turnier &t, const Freigabestand &s, int ri)
{
    if (s.zustand == Turnierzustand::Abgeschlossen)
        return true;
    if (s.laufend >= 0 && ri >= s.laufend)
        return false;
    return rundeEntschieden(t, s, ri) && !folgerundeOhneBeste(t, ri);
}

Gesamtergebnis freigegebenerStand(const Turnier &t, const Freigabestand &s, const Regelwerk &regeln, int *offeneRunde)
{
    if (t.voll)
        return ohneVerborgene(freigegebenerStand(*t.voll, s, regeln, offeneRunde), t);
    int offen = s.laufend;
    // Ist erst die Hoffnungsrunde oder das Kleine Finale angelegt, stünden die
    // Besten als ausgeschieden da: die Runde davor gilt dann noch als offen.
    while (offen > 0 && folgerundeOhneBeste(t, offen - 1))
        --offen;
    if (offeneRunde)
        *offeneRunde = offen;
    if (offen < 0)
        return gesamtergebnisImTurnier(t, regeln);
    Gesamtergebnis g = zwischenergebnis(t, offen, regeln);
    const std::vector<int> imTurnier = nochImTurnier(t, offen);
    const auto dabei = [&](const Ergebniszeile &z) { return std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end(); };
    const auto rest = std::stable_partition(g.zeilen.begin(), g.zeilen.end(), dabei);
    std::sort(g.zeilen.begin(), rest, [](const Ergebniszeile &a, const Ergebniszeile &b) { return a.startnummer < b.startnummer; });
    for (auto z = g.zeilen.begin(); z != rest; ++z) {
        z->platz = {};
        z->kreuze = -1;
    }
    return g;
}

} // namespace tz

#include "kern/testmodus.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/ajsskating.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <random>
#include <set>
#include <string_view>

namespace tz {

namespace {

constexpr std::string_view kTestvorsatz = "test:";

std::string_view ohneRand(std::string_view s)
{
    const auto a = s.find_first_not_of(" \t");
    return a == std::string_view::npos ? std::string_view{} : s.substr(a, s.find_last_not_of(" \t") - a + 1);
}

} // namespace

bool istTesttitel(std::string_view titel)
{
    titel = ohneRand(titel);
    return titel.size() >= kTestvorsatz.size()
           && std::equal(kTestvorsatz.begin(), kTestvorsatz.end(), titel.begin(),
                         [](char p, char c) { return p == std::tolower(static_cast<unsigned char>(c)); });
}

bool istTestveranstaltung(const Veranstaltung &v) { return istTesttitel(v.titel); }

std::string titelMitTest(std::string_view titel)
{
    titel = ohneRand(titel);
    return istTesttitel(titel) ? std::string(titel) : "Test: " + std::string(titel);
}

std::string titelOhneTest(std::string_view titel)
{
    titel = ohneRand(titel);
    while (istTesttitel(titel))
        titel = ohneRand(titel.substr(kTestvorsatz.size()));
    return std::string(titel);
}

namespace {

class Zufallswertung {
public:
    Zufallswertung(std::size_t paare, unsigned startwert) : m_zufall(startwert), m_staerke(paare)
    {
        for (double &s : m_staerke)
            s = m_normal(m_zufall);
    }
    // Eindruck eines Wertungsrichters von einem Paar in einem Tanz (höher = besser).
    double eindruck(int paar) { return m_staerke[static_cast<std::size_t>(paar)] + 0.6 * m_normal(m_zufall); }
    // Die Paare in der Reihenfolge eines Wertungsrichters, bestes zuerst.
    std::vector<int> reihenfolge(const std::vector<int> &paare)
    {
        std::vector<std::pair<double, int>> x;
        for (int p : paare)
            x.push_back({-eindruck(p), p});
        std::sort(x.begin(), x.end());
        std::vector<int> r;
        for (const auto &e : x)
            r.push_back(e.second);
        return r;
    }

private:
    std::mt19937 m_zufall;
    std::normal_distribution<double> m_normal;
    std::vector<double> m_staerke;
};

// AJS 24: im Finale jeder Wert nur einmal, in der Auswahlrunde kein offener Gleichstand an der Grenze.
int fuelleAjsMitSkating(Runde &r, int taenze, const std::vector<int> &richter, Zufallswertung &z)
{
    const AjsRegeln &g = r.ajs.regeln;
    const bool finale = istPlatzierungsrunde(r);
    int neu = 0;
    for (int d = 0; d < taenze; ++d)
        for (int id : richter) {
            if (ajsGruppeVon(r.ajs, id) < 0 || ajsAusgefallen(r.ajs, id))
                continue;
            const std::size_t spalten = ajsSpalten(r.ajs, d).size(), n = r.startnummern.size();
            for (std::size_t k = 0; k < spalten; ++k) {
                std::vector<int> werte(n, -1);
                std::vector<int> offen;
                for (std::size_t s = 0; s < n; ++s) {
                    if (feldDurchAusfall(r, d, static_cast<int>(s)))
                        continue;
                    werte[s] = ajsWert(ajsWertung(r.ajs, d, r.startnummern[s], id), static_cast<int>(k));
                    if (werte[s] < 0)
                        offen.push_back(static_cast<int>(s));
                }
                if (offen.empty())
                    continue;
                neu += static_cast<int>(offen.size());
                const auto belegt = [&](int w) { return finale && std::find(werte.begin(), werte.end(), w) != werte.end(); };
                for (int s : offen) {
                    int w = g.wertMin + static_cast<int>(std::lround((g.wertMax - g.wertMin) * (0.8 + 0.05 * z.eindruck(s)) / g.schritt)) * g.schritt;
                    w = std::clamp(w, g.wertMin, g.wertMax);
                    for (int weg = g.schritt; belegt(w); weg += g.schritt) // nächster freier Wert, abwechselnd darüber und darunter
                        for (int x : {w - weg, w + weg})
                            if (x >= g.wertMin && x <= g.wertMax && !belegt(x)) {
                                w = x;
                                break;
                            }
                    werte[static_cast<std::size_t>(s)] = w;
                }
                if (!finale)
                    if (const AjsKreuze x = ajsKreuzeAusWerten(werte, r.zuQualifizieren); !x.grenzgleich.empty())
                        if (const auto y = ajsWaehleAnGrenze(werte, r.zuQualifizieren, {x.grenzgleich.begin(), x.grenzgleich.begin() + x.zuWaehlen},
                                                             g.schritt, g.wertMax);
                            !y.empty())
                            werte = y;
                for (std::size_t s = 0; s < n; ++s) {
                    if (werte[s] < 0)
                        continue;
                    std::vector<int> zeile;
                    for (std::size_t i = 0; i < spalten; ++i)
                        zeile.push_back(i == k ? werte[s] : ajsWert(ajsWertung(r.ajs, d, r.startnummern[s], id), static_cast<int>(i)));
                    setzeAjsWerte(r.ajs, d, r.startnummern[s], id, zeile);
                }
            }
        }
    return neu;
}

int fuelleAjs(Runde &r, int taenze, const std::vector<int> &richter, Zufallswertung &z)
{
    const AjsRegeln &g = r.ajs.regeln;
    if (g.schritt <= 0 || g.wertMax <= g.wertMin)
        return 0;
    if (ajsMitSkating(g))
        return fuelleAjsMitSkating(r, taenze, richter, z);
    const double spanne = g.wertMax - g.wertMin;
    auto wert = [&](int paar) {
        const double eindruck = 0.65 + 0.07 * z.eindruck(paar);
        const double w = g.wertMin + spanne * (ajsNotensumme(g) ? 1 - eindruck : eindruck); // Noten: 1 ist die beste
        return std::clamp(static_cast<int>(std::lround(w / g.schritt)) * g.schritt, g.wertMin, g.wertMax);
    };
    int neu = 0;
    if (ajsBuchstaben(g) || ajsEinstufung(g)) { // Punkte und dazu passende Buchstaben bzw. eine Klasse
        for (int d = 0; d < taenze; ++d)
            for (int id : richter) {
                if (ajsGruppeVon(r.ajs, id) < 0 || ajsAusgefallen(r.ajs, id))
                    continue;
                std::vector<int> paare;
                for (int s = 0; s < static_cast<int>(r.startnummern.size()); ++s)
                    if (!feldDurchAusfall(r, d, s))
                        paare.push_back(s);
                const auto folge = z.reihenfolge(paare); // bester zuerst
                const int spalten = static_cast<int>(ajsSpalten(r.ajs, d, ajsGruppeVon(r.ajs, id)).size());
                for (std::size_t platz = 0; platz < folge.size(); ++platz) {
                    const int nr = r.startnummern[static_cast<std::size_t>(folge[platz])];
                    const AjsEintrag *e = ajsWertung(r.ajs, d, nr, id);
                    std::vector<int> werte;
                    const int vorher = neu;
                    for (int k = 0; k < spalten; ++k) {
                        werte.push_back(ajsWert(e, k));
                        const auto regel = std::find_if(g.komponenten.begin(), g.komponenten.end(), [k](const AjsKomponentenregel &x) { return x.wert == k; });
                        if (werte.back() >= 0 || regel == g.komponenten.end())
                            continue;
                        const auto n = regel->stufen.size();
                        const auto anteil = static_cast<double>(platz) / static_cast<double>(folge.size());
                        if (n == 0) {
                            const int hoechstens = regel->hoechstens > 0 ? regel->hoechstens : g.wertMax;
                            werte.back() = std::max(g.wertMin, hoechstens - static_cast<int>(anteil * (hoechstens - g.wertMin)) / g.schritt * g.schritt);
                        } else if (ajsEinstufung(g)) {
                            werte.back() = regel->stufen[std::min(n - 1, static_cast<std::size_t>(anteil * static_cast<double>(n)))].second;
                        } else {
                            werte.back() = regel->stufen[std::min(n - 1, platz / static_cast<std::size_t>(std::max(1, ajsBuchstabenJeWr(g, static_cast<int>(r.startnummern.size())))))].second;
                        }
                        ++neu;
                    }
                    if (neu != vorher)
                        setzeAjsWerte(r.ajs, d, nr, id, werte);
                }
            }
        return neu;
    }
    for (int d = 0; d < taenze; ++d)
        for (int id : richter) {
            if (ajsGruppeVon(r.ajs, id) < 0 || ajsAusgefallen(r.ajs, id))
                continue;
            for (int s = 0; s < static_cast<int>(r.startnummern.size()); ++s) {
                if (feldDurchAusfall(r, d, s))
                    continue;
                const int nr = r.startnummern[static_cast<std::size_t>(s)];
                const AjsEintrag *e = ajsWertung(r.ajs, d, nr, id);
                std::vector<int> werte;
                const int vorher = neu;
                for (int k = 0; k < static_cast<int>(ajsSpalten(r.ajs, d, ajsGruppeVon(r.ajs, id)).size()); ++k) {
                    werte.push_back(ajsWert(e, k));
                    if (werte.back() < 0) {
                        werte.back() = wert(s);
                        ++neu;
                    }
                }
                if (neu != vorher)
                    setzeAjsWerte(r.ajs, d, nr, id, werte);
            }
        }
    return neu;
}

int fuelleZettelsummen(Turnier &t, Runde &r, int taenze, const std::vector<int> &richter, Zufallswertung &z)
{
    int neu = 0;
    for (int id : richter) {
        std::vector<int> summen(r.startnummern.size(), 0);
        for (int d = 0; d < taenze; ++d) {
            std::vector<int> paare;
            for (int s = 0; s < static_cast<int>(r.startnummern.size()); ++s)
                if (!feldDurchAusfall(r, d, s))
                    paare.push_back(s);
            const auto folge = z.reihenfolge(paare);
            for (std::size_t i = 0; i < folge.size() && static_cast<int>(i) < r.zuQualifizieren; ++i)
                ++summen[static_cast<std::size_t>(folge[i])];
        }
        for (std::size_t s = 0; s < summen.size(); ++s)
            if (zettelsumme(r, id, r.startnummern[s]) < 0) {
                r.zettelsummen.push_back({id, r.startnummern[s], summen[s]});
                ++neu;
            }
    }
    rechneZettelsummen(t, r);
    return neu;
}

int fuelleKreuzsummen(Runde &r, int taenze, int richter, Zufallswertung &z)
{
    std::vector<int> summen(r.startnummern.size(), 0);
    for (int d = 0; d < taenze; ++d) {
        std::vector<int> paare;
        for (int s = 0; s < static_cast<int>(r.startnummern.size()); ++s)
            if (!feldDurchAusfall(r, d, s))
                paare.push_back(s);
        for (int w = 0; w < richter; ++w) {
            const auto folge = z.reihenfolge(paare);
            for (std::size_t i = 0; i < folge.size() && static_cast<int>(i) < r.zuQualifizieren; ++i)
                ++summen[static_cast<std::size_t>(folge[i])];
        }
    }
    int neu = 0;
    r.kreuzsummen.resize(r.startnummern.size(), -1);
    for (std::size_t s = 0; s < summen.size(); ++s)
        if (r.kreuzsummen[s] < 0) {
            r.kreuzsummen[s] = summen[s];
            ++neu;
        }
    return neu;
}

} // namespace

int fuelleRundeZufaellig(Turnier &t, int ri, unsigned startwert)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return 0;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> richter = effektiveWertungsrichter(t, r);
    const std::size_t taenze = effektiveTaenze(t, r).size();
    const std::size_t n = r.startnummern.size();
    Zufallswertung z(n, startwert);

    const Erfassungsart art = erfassungsart(r);
    if (art == Erfassungsart::AjsWerte)
        return fuelleAjs(r, static_cast<int>(taenze), richter, z);
    const bool kreuze = art == Erfassungsart::Kreuze;
    if (kreuze && r.eingabeart == Eingabeart::Kreuzsumme && r.maske == Eingabemaske::Summenzettel)
        return fuelleZettelsummen(t, r, static_cast<int>(taenze), richter, z);
    if (kreuze && r.eingabeart == Eingabeart::Kreuzsumme)
        return fuelleKreuzsummen(r, static_cast<int>(taenze), static_cast<int>(richter.size()), z);

    r.wertungen.resize(taenze);
    for (auto &tanz : r.wertungen) {
        tanz.resize(n);
        for (auto &zeile : tanz)
            zeile.resize(richter.size(), 0);
    }
    int neu = 0;
    if (r.begegnungen && !r.auslosung.gruppen.empty()) { // K.-o.: je Paarung ein Kreuz von jedem Wertungsrichter
        for (std::size_t w = 0; w < richter.size(); ++w) {
            if (std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), richter[w]) != r.erfassteZettel.end())
                continue;
            for (std::size_t d = 0; d < taenze; ++d)
                for (const std::vector<int> &paarung : r.auslosung.gruppen[std::min(d, r.auslosung.gruppen.size() - 1)]) {
                    std::vector<int> da;
                    bool schon = false;
                    for (int nr : paarung)
                        if (const int s = static_cast<int>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin());
                            s < static_cast<int>(n) && !feldDurchAusfall(r, static_cast<int>(d), s)) {
                            da.push_back(s);
                            schon = schon || r.wertungen[d][static_cast<std::size_t>(s)][w] > 0;
                        }
                    if (da.empty() || schon)
                        continue;
                    r.wertungen[d][static_cast<std::size_t>(z.reihenfolge(da).front())][w] = 1;
                    ++neu;
                }
            r.erfassteZettel.push_back(richter[w]);
            r.zettelstandBekannt = true;
            ++neu;
        }
        return neu;
    }
    for (std::size_t w = 0; w < richter.size(); ++w) {
        const bool erfasst = std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), richter[w]) != r.erfassteZettel.end();
        if (kreuze && erfasst)
            continue;
        for (std::size_t d = 0; d < taenze; ++d) {
            auto &tanz = r.wertungen[d];
            std::vector<int> offen;    // Paare ohne Wertung
            std::set<int> vergeben;    // Endrunde: schon eingetragene Plätze
            int bewertbar = 0, gesetzt = 0;
            for (int s = 0; s < static_cast<int>(n); ++s) {
                if (feldDurchAusfall(r, static_cast<int>(d), s)
                    || (!kreuze && feldIstLift(t, r, static_cast<int>(d), s, static_cast<int>(w))))
                    continue;
                ++bewertbar;
                const int x = tanz[static_cast<std::size_t>(s)][w];
                if (x == 0) {
                    offen.push_back(s);
                } else {
                    ++gesetzt;
                    vergeben.insert(x);
                }
            }
            int platz = 0;
            for (int s : z.reihenfolge(offen)) {
                int &feld = tanz[static_cast<std::size_t>(s)][w];
                if (kreuze) {
                    if (gesetzt >= r.zuQualifizieren)
                        break;
                    feld = 1;
                    ++gesetzt;
                } else {
                    do
                        ++platz;
                    while (vergeben.count(platz));
                    if (platz > bewertbar) // widersprüchliche Handeingabe: Rest bleibt offen
                        break;
                    feld = platz;
                }
                ++neu;
            }
        }
        if (!erfasst) {
            setzeZettelErfasst(r, richter[w], true);
            ++neu;
        }
    }
    return neu;
}

int ajsTestziel(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const int n = static_cast<int>(t.runden.at(static_cast<std::size_t>(ri)).startnummern.size());
    const Phase *schnitt = punkteschnittphase(t, ri, regeln);
    // Übliche Feldgrößen (ajsRundentyp): 24, 12, sonst Finale.
    return std::min(n, schnitt ? punkteschnittVorschlag(*schnitt, n) : n > 28 ? 24 : n > 14 ? 12 : regeln.regeln.runden.endrundePaare);
}

bool testrundeHatSchnitt(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Runde &r = t.runden.at(static_cast<std::size_t>(ri));
    if (istPlatzierungsrunde(r))
        return true;
    const Erfassungsart art = erfassungsart(r);
    if (art == Erfassungsart::AjsWerte) {
        if (!punkteschnittphase(t, ri, regeln))
            return true;
        const Punkteschnittwahl w = punkteschnittWahl(t, ri, ajsTestziel(t, ri, regeln), regeln);
        return w.alle > 0 || w.ohne > 0 || w.abwaegung.noetig();
    }
    if (art != Erfassungsart::Kreuze)
        return true;
    const Schnittanalyse a = schnittanalyse(t, ri, regeln);
    return std::any_of(a.optionen.begin(), a.optionen.end(),
                       [](const Schnittoption &o) { return o.paare >= 2 && o.zulaessigkeit != Zulaessigkeit::Unzulaessig; });
}

StarterArt starterartDesTurniers(const Turnier &t, const Regelwerk &regeln)
{
    if (const Ablaufbezug b = ablaufDesTurniers(t, regeln); b.art && !b.art->teilnehmer.art.empty()) {
        const std::string &a = b.art->teilnehmer.art;
        return a == "gruppe" || a == "mannschaft" ? StarterArt::Team : a == "einzel" ? StarterArt::Einzel : StarterArt::Paar;
    }
    std::string name = t.wettbewerbsart;
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char *team : {"formation", "mannschaft", "team", "gruppe", "group"}) // vor Solo: „Solo-Formation“
        if (name.find(team) != std::string::npos)
            return StarterArt::Team;
    return name.find("solo") != std::string::npos ? StarterArt::Einzel : StarterArt::Paar;
}

int legeTeststarterAn(Veranstaltung &v, int turnierIndex, int anzahl, StarterArt art)
{
    if (turnierIndex < 0 || turnierIndex >= static_cast<int>(v.turniere.size()))
        return 0;
    static const char *const partner[] = {"Anton", "Bernd", "Carsten", "David", "Emil", "Felix", "Georg"};
    static const char *const partnerin[] = {"Anna", "Birgit", "Clara", "Doris", "Eva", "Franziska", "Greta", "Hanna", "Ines"};
    static const char *const vereine[] = {"TSC Testhausen", "TC Probestadt", "TSG Musterdorf", "Tanzclub Beispielheim", "TSA Versuchsberg"};
    for (int i = 0; i < anzahl; ++i) {
        Starter s;
        s.id = naechsteId(v.starter);
        const auto n = static_cast<std::size_t>(s.id);
        s.art = art;
        const std::string name = "Test-" + std::to_string(s.id);
        if (art == StarterArt::Team) {
            s.teamname = "Team " + name;
        } else {
            s.partner = {partner[n % std::size(partner)], name, {}, {}};
            if (art == StarterArt::Paar)
                s.partnerin = {partnerin[n % std::size(partnerin)], name, {}, {}};
        }
        s.verein.name = vereine[n % std::size(vereine)];
        v.starter.push_back(s);
        melde(v, v.turniere[static_cast<std::size_t>(turnierIndex)], s.id);
    }
    return std::max(0, anzahl);
}

} // namespace tz

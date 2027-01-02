#include "auslosung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"

#include <algorithm>

namespace tz {

// SplitMix64 (gemeinfreier Standardalgorithmus, feste 64-Bit-Arithmetik).
std::uint64_t Zufall::naechste()
{
    std::uint64_t z = (m_zustand += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::uint64_t Zufall::unter(std::uint64_t grenze)
{
    if (grenze <= 1)
        return 0;
    // Werte oberhalb des größten Vielfachen von `grenze` verwerfen.
    const std::uint64_t schwelle = (0 - grenze) % grenze; // = 2^64 mod grenze
    for (;;) {
        const std::uint64_t r = naechste();
        if (r >= schwelle)
            return r % grenze;
    }
}

namespace {

std::vector<std::vector<int>> teile(std::vector<int> folge, int gruppen, Zufall &zufall)
{
    // Fisher-Yates, eigene Umsetzung (std::shuffle ist nicht plattformgleich).
    for (std::size_t i = folge.size(); i > 1; --i) {
        const std::size_t j = static_cast<std::size_t>(zufall.unter(i));
        std::swap(folge[i - 1], folge[j]);
    }
    const int n = static_cast<int>(folge.size());
    std::vector<std::vector<int>> ergebnis(gruppen);
    const int basis = n / gruppen;
    const int rest = n % gruppen;
    int pos = 0;
    for (int g = 0; g < gruppen; ++g) {
        const int groesse = basis + (g < rest ? 1 : 0);
        ergebnis[g].assign(folge.begin() + pos, folge.begin() + pos + groesse);
        std::sort(ergebnis[g].begin(), ergebnis[g].end());
        pos += groesse;
    }
    return ergebnis;
}

} // namespace

std::vector<int> antretendePaare(const Runde &r)
{
    std::vector<int> n = r.startnummern;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= 0)
            std::erase(n, a.startnummer);
    return n;
}

Auslosung loseGruppen(const std::vector<int> &startnummern, int taenze, int gruppen,
                      std::uint64_t startwert, bool jeTanzNeu)
{
    Auslosung a(std::max(taenze, 0));
    const int n = static_cast<int>(startnummern.size());
    if (n == 0)
        return a;
    gruppen = std::clamp(gruppen, 1, n);
    Zufall zufall(startwert);
    for (std::size_t t = 0; t < a.size(); ++t)
        a[t] = (t == 0 || jeTanzNeu) ? teile(startnummern, gruppen, zufall) : a[0];
    return a;
}

Auslosung festeGruppen(std::vector<int> nummern, int taenze, int gruppen)
{
    Auslosung a(static_cast<std::size_t>(std::max(taenze, 0)));
    const int n = static_cast<int>(nummern.size());
    if (n == 0)
        return a;
    std::sort(nummern.begin(), nummern.end());
    gruppen = std::clamp(gruppen, 1, n);
    std::vector<std::vector<int>> tanz;
    for (int g = 0, i = 0; g < gruppen; ++g) {
        const int groesse = n / gruppen + (g < n % gruppen ? 1 : 0);
        tanz.emplace_back(nummern.begin() + i, nummern.begin() + i + groesse);
        i += groesse;
    }
    std::fill(a.begin(), a.end(), tanz);
    return a;
}

Losart losartDesTurniers(const Turnier &t)
{
    if (verbandDesTurniers(t) != Verband::TAF) // feste Gruppen: WDSF (5.3) und DTV (Anforderungen 2014, 1.2)
        return t.losart;
    return t.losart == Losart::FesteGruppen ? Losart::JeTanz : t.losart;
}

int planmaessigePaare(const Turnier &t, const Runde &r)
{
    const int feld = static_cast<int>(r.startnummern.size());
    for (std::size_t i = 1; i < t.runden.size(); ++i) {
        if (&t.runden[i] != &r)
            continue;
        const Runde &davor = t.runden[i - 1];
        if (zielDerRunde(davor) <= 0)
            return feld;
        const auto neu = std::count_if(r.startnummern.begin(), r.startnummern.end(), [&](int nr) {
            return std::find(davor.startnummern.begin(), davor.startnummern.end(), nr) == davor.startnummern.end();
        });
        return std::min(feld, zielDerRunde(davor) + static_cast<int>(neu));
    }
    return feld;
}

Losart losartDerRunde(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    const Rundenregeln &rr = regeln.regeln.runden;
    if (t.losartGewaehlt || t.losart != Losart::JeTanz || rr.alleTaenzeGleichAb <= 0 || planmaessigePaare(t, r) < rr.alleTaenzeGleichAb
        || std::find(rr.alleTaenzeGleichNicht.begin(), rr.alleTaenzeGleichNicht.end(), t.turnierform) != rr.alleTaenzeGleichNicht.end())
        return losartDesTurniers(t);
    return Losart::AlleTaenzeGleich;
}

void loseRunde(const Turnier &t, Runde &r, Losart art, int gruppen, std::uint64_t startwert, const std::string &zeitpunkt)
{
    const int taenze = static_cast<int>((r.taenze.empty() ? t.taenze : r.taenze).size());
    r.auslosung.gruppen = art == Losart::FesteGruppen ? festeGruppen(antretendePaare(r), taenze, gruppen)
                                                      : loseGruppen(antretendePaare(r), taenze, gruppen, startwert, art == Losart::JeTanz);
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    r.auslosung.jeTanz = art == Losart::JeTanz;
    r.auslosung.startwert = art == Losart::FesteGruppen ? 0 : static_cast<int>(startwert % 1000000);
    r.auslosung.zeitpunkt = zeitpunkt;
}

void sortiereGruppen(Auslosung &a)
{
    for (auto &tanz : a)
        for (auto &g : tanz)
            std::sort(g.begin(), g.end());
}

bool hatAuslosung(const Runde &r)
{
    return r.auslosung.herkunft != Losherkunft::Keine && !r.auslosung.gruppen.empty();
}

std::vector<std::string> pruefeAuslosung(const Auslosung &a, const std::vector<int> &startnummern, int taenze,
                                         const std::vector<std::string> &taenzeNamen)
{
    std::vector<std::string> h;
    if (static_cast<int>(a.size()) != taenze) {
        h.push_back(satz("Einteilung für %1 Tänze, die Runde hat %2.", a.size(), taenze));
        return h;
    }
    for (std::size_t t = 0; t < a.size(); ++t) {
        const std::string tanz = t < taenzeNamen.size() ? taenzeNamen[t] : satz("Tanz %1", t + 1);
        std::vector<int> gesehen;
        for (std::size_t g = 0; g < a[t].size(); ++g) {
            if (a[t][g].empty())
                h.push_back(satz("%1: Gruppe %2 ist leer.", tanz, g + 1));
            for (int nr : a[t][g]) {
                if (std::find(startnummern.begin(), startnummern.end(), nr) == startnummern.end())
                    h.push_back(satz("%1: Nr. %2 tanzt in dieser Runde nicht.", tanz, nr));
                else if (std::find(gesehen.begin(), gesehen.end(), nr) != gesehen.end())
                    h.push_back(satz("%1: Nr. %2 ist mehrfach eingeteilt.", tanz, nr));
                gesehen.push_back(nr);
            }
        }
        for (int nr : startnummern)
            if (std::find(gesehen.begin(), gesehen.end(), nr) == gesehen.end())
                h.push_back(satz("%1: Nr. %2 fehlt.", tanz, nr));
    }
    return h;
}

bool auslosungPasst(const Turnier &t, const Runde &r)
{
    if (!hatAuslosung(r))
        return false;
    const int taenze = static_cast<int>((r.taenze.empty() ? t.taenze : r.taenze).size());
    if (pruefeAuslosung(r.auslosung.gruppen, r.startnummern, taenze).empty())
        return true;
    // Vor der Runde zurückgezogen: in der Auslosung durch den Nachrücker ersetzt, herausgenommen oder noch eingeteilt.
    std::vector<int> aktiv = r.startnummern;
    Auslosung gruppen = r.auslosung.gruppen;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= 0) {
            std::erase(aktiv, a.startnummer);
            for (auto &tanz : gruppen)
                for (auto &g : tanz)
                    std::erase(g, a.startnummer);
        }
    for (auto &tanz : gruppen)
        std::erase_if(tanz, [](const auto &g) { return g.empty(); });
    return aktiv.size() < r.startnummern.size() && pruefeAuslosung(gruppen, aktiv, taenze).empty();
}

namespace {

bool steht(const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); }

// Gruppen eines Tanzes auf das Feld bringen: Fehlende und Doppelte heraus, Neue in die kleinste Gruppe.
void passeTanzAn(std::vector<std::vector<int>> &tanz, const std::vector<int> &startnummern)
{
    std::vector<int> gesehen;
    for (auto &gruppe : tanz) {
        std::vector<int> bleibt;
        for (int nr : gruppe)
            if (steht(startnummern, nr) && !steht(gesehen, nr)) {
                bleibt.push_back(nr);
                gesehen.push_back(nr);
            }
        gruppe = std::move(bleibt);
    }
    tanz.erase(std::remove_if(tanz.begin(), tanz.end(), [](const auto &g) { return g.empty(); }), tanz.end());
    for (int nr : startnummern) {
        if (steht(gesehen, nr))
            continue;
        if (tanz.empty())
            tanz.push_back({});
        std::size_t kleinste = tanz.size() - 1;
        for (std::size_t g = tanz.size(); g-- > 0;)
            if (tanz[g].size() < tanz[kleinste].size())
                kleinste = g;
        tanz[kleinste].push_back(nr);
        gesehen.push_back(nr);
    }
}

} // namespace

Auslosung passeAuslosungAn(const Auslosung &alt, const std::vector<int> &startnummern, int taenze)
{
    Auslosung a = alt;
    if (taenze <= 0)
        return {};
    if (a.empty())
        a.push_back({});
    while (static_cast<int>(a.size()) < taenze)
        a.push_back(a.front());
    a.resize(static_cast<std::size_t>(taenze));
    for (auto &tanz : a)
        passeTanzAn(tanz, startnummern);
    sortiereGruppen(a);
    return a;
}

static bool istStartnummer(const std::string &wort)
{
    return wort.size() <= 6 && std::all_of(wort.begin(), wort.end(), [](char c) { return c >= '0' && c <= '9'; }) && std::stoi(wort) > 0;
}

static std::vector<std::string> woerter(const std::string &zeile)
{
    std::vector<std::string> l;
    for (std::size_t i = 0; (i = zeile.find_first_not_of(" ,;\t\r", i)) != std::string::npos;) {
        const std::size_t ende = std::min(zeile.find_first_of(" ,;\t\r", i), zeile.size());
        l.push_back(zeile.substr(i, ende - i));
        i = ende;
    }
    return l;
}

std::vector<std::vector<int>> leseGruppenZeilen(const std::vector<std::string> &zeilen,
                                                std::vector<std::string> *fehler)
{
    std::vector<std::vector<int>> gruppen;
    for (std::size_t z = 0; z < zeilen.size(); ++z) {
        std::vector<int> gruppe;
        for (const std::string &wort : woerter(zeilen[z])) {
            if (istStartnummer(wort))
                gruppe.push_back(std::stoi(wort));
            else if (fehler)
                fehler->push_back(satz("Zeile %1: „%2“ ist keine Startnummer.", z + 1, wort));
        }
        if (!gruppe.empty())
            gruppen.push_back(std::move(gruppe));
    }
    return gruppen;
}

Auslosung baueAuslosung(const std::vector<std::vector<std::vector<int>>> &jeTanz, int taenze, bool alleGleich)
{
    Auslosung a;
    if (taenze <= 0)
        return a;
    if (alleGleich) {
        a.assign(static_cast<std::size_t>(taenze), jeTanz.empty() ? std::vector<std::vector<int>>{} : jeTanz.front());
        sortiereGruppen(a);
        return a;
    }
    a = jeTanz;
    sortiereGruppen(a);
    return a;
}

} // namespace tz

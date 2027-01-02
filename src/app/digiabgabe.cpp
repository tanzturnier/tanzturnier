#include "digiabgabe.h"

#include "kern/ablauf.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>

#include <algorithm>
#include <set>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

// Was für den Zettel eines Wertungsrichters schon in der Runde steht.
bool ajsErfasst(const Runde &r, int tanz, int wr)
{
    return std::ranges::any_of(r.ajs.wertungen, [&](const AjsEintrag &e) {
        return e.tanz == tanz && e.wertungsrichterId == wr && (e.wert1 >= 0 || e.wert2 >= 0);
    });
}

bool zettelErfasst(const Runde &r, int wr)
{
    return std::ranges::count(r.erfassteZettel, wr)
           || std::ranges::count(r.erfassteTanzzettel, wr, &Tanzzettel::wertungsrichterId)
           || std::ranges::any_of(r.lifts, [wr](const auto &l) { return l.wertungsrichterId == wr; });
}

bool spalteBewertet(const Runde &r, std::ptrdiff_t j)
{
    for (const auto &tanz : r.wertungen)
        for (const auto &paar : tanz)
            if (j < static_cast<int>(paar.size()) && paar[j])
                return true;
    return false;
}

bool liftsGleich(const Runde &r, const DigiBogen &b)
{
    std::set<std::pair<std::string, int>> imModell, aufDemBogen;
    for (const auto &l : r.lifts)
        if (l.wertungsrichterId == b.wertungsrichterId)
            imModell.emplace(l.tanz, l.startnummer);
    for (size_t d = 0; d < b.lifts.size() && d < b.taenze.size(); ++d)
        for (int nr : b.lifts[d])
            aufDemBogen.emplace(b.taenze[d], nr);
    return imModell == aufDemBogen;
}

bool werteGleich(const Runde &r, const DigiBogen &b, size_t j)
{
    for (size_t d = 0; d < b.werte.size(); ++d) {
        if (r.wertungen[d].size() != b.werte[d].size())
            return false;
        for (size_t i = 0; i < b.werte[d].size(); ++i)
            if (r.wertungen[d][i].size() <= j || r.wertungen[d][i][j] != b.werte[d][i])
                return false;
    }
    return true;
}

} // namespace

const Runde *gewerteteRunde(const Veranstaltung &v, int id, int ri)
{
    for (const auto &t : v.turniere)
        if (t.id == id && t.ablauf.schritt == Ablaufschritt::Wertung
            && turnierstand(t).zustand == Turnierzustand::Laeuft && t.ablauf.runde == ri
            && ri >= 0 && ri < static_cast<int>(t.runden.size()))
            return &t.runden[ri];
    return nullptr;
}

Runde *gewerteteRunde(Veranstaltung &v, int id, int ri)
{
    return const_cast<Runde *>(gewerteteRunde(std::as_const(v), id, ri));
}

QString digiAbgabeHindernis(const Veranstaltung &v, const DigiFreigabe &f, int wr)
{
    const Runde *r = gewerteteRunde(v, f.turnierId, f.rundenIndex);
    if (!r || r->eingabeart == Eingabeart::Kreuzsumme)
        return Texte::tr("Die Runde ist nicht mehr zur Einzelwertung geöffnet.");
    for (const auto &t : v.turniere) {
        if (t.id != f.turnierId)
            continue;
        const auto &ids = effektiveWertungsrichter(t, *r);
        if (ids != f.wertungsrichterIds || effektiveTaenze(t, *r) != f.taenze || r->startnummern != f.startnummern)
            return Texte::tr("Die Runde wurde geändert. Bitte gleich noch einmal versuchen.");
        const auto j = std::find(ids.begin(), ids.end(), wr) - ids.begin();
        if (f.tanz >= 0) { // AJS: ein Bogen je Tanz
            if (ajsErfasst(*r, f.tanz, wr))
                return Texte::tr("Für diesen Zettel liegen bereits manuelle Eingaben vor.");
            continue;
        }
        if (zettelErfasst(*r, wr))
            return Texte::tr("Für diesen Zettel liegt bereits eine Wertung vor.");
        if (spalteBewertet(*r, j))
            return Texte::tr("Für diesen Zettel liegen bereits manuelle Eingaben vor.");
    }
    return {};
}

bool bogenUnveraendertImModell(const Veranstaltung &v, const DigiBogen &b)
{
    const Runde *r = gewerteteRunde(v, b.turnierId, b.rundenIndex);
    if (!r || r->eingabeart == Eingabeart::Kreuzsumme)
        return false;
    const auto t = std::ranges::find(v.turniere, b.turnierId, &Turnier::id);
    if (b.tanz >= 0)
        return effektiveTaenze(*t, *r) == b.taenze && ajsBogenStehtImModell(*r, b);
    if (r->startnummern != b.startnummern || effektiveTaenze(*t, *r) != b.taenze
        || r->wertungen.size() != b.werte.size()
        || !std::ranges::count(r->erfassteZettel, b.wertungsrichterId) || !liftsGleich(*r, b))
        return false;
    const auto &ids = effektiveWertungsrichter(*t, *r);
    const size_t j = std::find(ids.begin(), ids.end(), b.wertungsrichterId) - ids.begin();
    return j != ids.size() && werteGleich(*r, b, j);
}

} // namespace tz

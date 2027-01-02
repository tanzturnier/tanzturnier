#include "wdsfpruefsumme.h"

#include "kern/ajs.h"
#include "kern/begriffe.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QByteArray>
#include <QCryptographicHash>

#include <algorithm>
#include <map>
#include <set>

namespace tz {

int wdsfPruefsumme(std::vector<std::pair<std::string, std::string>> taenze)
{
    std::stable_sort(taenze.begin(), taenze.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QByteArray alle; // binär aneinander, nicht als Hex-Text
    for (const auto &[name, text] : taenze)
        alle += QCryptographicHash::hash(QByteArray::fromStdString(text), QCryptographicHash::Sha1);
    const QByteArray h = QCryptographicHash::hash(alle, QCryptographicHash::Sha1);
    return (static_cast<unsigned char>(h[18]) * 256 + static_cast<unsigned char>(h[19])) % 10000;
}

std::string wdsfTextKreuze(const std::vector<int> &startnummern, const std::vector<int> &werte)
{
    std::set<int> an;
    for (std::size_t i = 0; i < startnummern.size() && i < werte.size(); ++i)
        if (werte[i] > 0)
            an.insert(startnummern[i]);
    std::string s;
    for (int nr : an)
        s += std::to_string(nr);
    return s;
}

std::string wdsfTextPlaetze(const std::vector<int> &startnummern, const std::vector<int> &werte)
{
    std::set<std::pair<int, int>> folge; // Platz, Startnummer
    for (std::size_t i = 0; i < startnummern.size() && i < werte.size(); ++i)
        if (werte[i] > 0)
            folge.insert({werte[i], startnummern[i]});
    std::string s;
    for (const auto &[platz, nr] : folge)
        s += std::to_string(nr);
    return s;
}

std::string wdsfTextAjs(const std::vector<int> &startnummern, const std::vector<int> &wert1, const std::vector<int> &wert2)
{
    return wdsfTextAjs(startnummern, {wert1, wert2});
}

std::string wdsfTextAjs(const std::vector<int> &startnummern, const std::vector<std::vector<int>> &spalten)
{
    // 875 → "8.75", 750 → "7.5", 900 → "9"
    const auto zahl = [](int w) {
        std::string s = std::to_string(w / 100);
        if (const int rest = w % 100; rest) {
            s += "." + std::to_string(rest / 10);
            if (rest % 10)
                s += std::to_string(rest % 10);
        }
        return s;
    };
    std::map<int, std::string> folge;
    for (std::size_t i = 0; !spalten.empty() && i < startnummern.size() && i < spalten[0].size(); ++i)
        if (spalten[0][i] >= 0)
            for (const auto &w : spalten)
                if (i < w.size() && w[i] >= 0)
                    folge[startnummern[i]] += zahl(w[i]);
    std::string s;
    for (const auto &[nr, text] : folge)
        s += std::to_string(nr) + text;
    return s;
}

static std::string tanzEnglisch(const std::string &tanz)
{
    const std::string e = englischerBegriff(tanz);
    return e.empty() ? tanz : e;
}

std::string wdsfRundenkuerzel(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]))
        return "F";
    if (istHoffnungsrunde(t, ri))
        return "R";
    int n = 0;
    for (int i = 0; i <= ri; ++i)
        n += !istHoffnungsrunde(t, i);
    return std::to_string(n);
}

namespace {

using Tanztexte = std::vector<std::pair<std::string, std::string>>;

// Absolute Wertung: je Tanz die Werte des Wertungsrichters; leer, solange einer fehlt.
Tanztexte ajsTexte(const Turnier &t, const Runde &r, int wrId)
{
    const auto &taenze = effektiveTaenze(t, r);
    Tanztexte texte;
    for (std::size_t d = 0; d < taenze.size(); ++d) {
        std::vector<std::vector<int>> werte(kAjsWerteHoechstens, std::vector<int>(r.startnummern.size(), -1));
        bool eine = false;
        for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
            const int nr = r.startnummern[s];
            if (std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(),
                            [&](const Rundenausfall &a) { return a.startnummer == nr && a.abTanz <= static_cast<int>(d); }))
                continue; // zählt im Ergebnis nicht
            const AjsEintrag *e = ajsWertung(r.ajs, static_cast<int>(d), nr, wrId);
            if (!e || e->wert1 < 0)
                return {};
            eine = true;
            for (int k = 0; k < kAjsWerteHoechstens; ++k)
                werte[static_cast<std::size_t>(k)][s] = ajsWert(e, k);
        }
        if (!eine)
            return {};
        texte.emplace_back(tanzEnglisch(taenze[d]), wdsfTextAjs(r.startnummern, werte));
    }
    return texte;
}

// Kreuze oder Plätze; leer ohne eine einzige Wertung.
Tanztexte kreuzeOderPlaetze(const Turnier &t, const Runde &r, int wrId)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto w = static_cast<std::size_t>(std::find(wr.begin(), wr.end(), wrId) - wr.begin());
    if (w >= wr.size() || r.wertungen.size() != taenze.size() || r.eingabeart != Eingabeart::Einzelkreuze)
        return {};
    const bool plaetze = istPlatzierungsrunde(r);
    bool etwas = false;
    Tanztexte texte;
    for (std::size_t d = 0; d < taenze.size(); ++d) {
        std::vector<int> werte;
        for (const auto &zeile : r.wertungen[d])
            werte.push_back(w < zeile.size() ? zeile[w] : 0);
        etwas = etwas || std::any_of(werte.begin(), werte.end(), [](int x) { return x > 0; });
        texte.emplace_back(tanzEnglisch(taenze[d]), plaetze ? wdsfTextPlaetze(r.startnummern, werte) : wdsfTextKreuze(r.startnummern, werte));
    }
    return etwas ? texte : Tanztexte{};
}

} // namespace

int wdsfPruefsummeDerRunde(const Turnier &t, int ri, int wrId)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return -1;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    Tanztexte texte = istAjsRunde(r) ? ajsTexte(t, r, wrId) : kreuzeOderPlaetze(t, r, wrId);
    return texte.empty() ? -1 : wdsfPruefsumme(std::move(texte));
}

} // namespace tz

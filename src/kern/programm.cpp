#include "programm.h"
#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <initializer_list>
#include <set>
#include <utility>

namespace tz {

namespace {

std::string vortag(const std::string &iso)
{
    int j = 0;
    unsigned m = 0, t = 0;
    if (std::sscanf(iso.c_str(), "%d-%u-%u", &j, &m, &t) != 3)
        return {};
    const std::chrono::year_month_day d{std::chrono::sys_days{std::chrono::year{j} / static_cast<int>(m) / static_cast<int>(t)}
                                        - std::chrono::days{1}};
    char puffer[32];
    std::snprintf(puffer, sizeof puffer, "%04d-%02u-%02u", static_cast<int>(d.year()), static_cast<unsigned>(d.month()),
                  static_cast<unsigned>(d.day()));
    return puffer;
}

// Tag, der um diese Uhrzeit läuft: bis 6 Uhr gehört die Nacht zum Abend davor,
// wenn dort etwas geplant ist (wie startHindernis).
std::string laufenderTag(const std::vector<std::string> &tage, const std::string &jetzt)
{
    const std::string heute = jetzt.substr(0, 10);
    if (jetzt.size() >= 13 && jetzt.substr(11, 2) < "06")
        if (const std::string g = vortag(heute); std::find(tage.begin(), tage.end(), g) != tage.end())
            return g;
    return heute;
}

} // namespace

std::string blockTitel(const std::string &titel, bool englisch)
{
    if (englisch)
        for (const auto &[de, en] : std::initializer_list<std::pair<const char *, const char *>>{
                 {"Pause", "Break"}, {"Umziehpause", "Costume change"}, {"Ehrung", "Awards"}, {"Eintanzen", "Practice"}, {"Siegerehrung", "Prize-giving"}})
            if (titel == de)
                return en;
    return titel;
}

std::string programmrundenName(const std::string &kennung, bool generalLook, bool englisch)
{
    if (!englisch || generalLook)
        return planrundenName(kennung, generalLook);
    if (kennung == "vorrunde")
        return "First round";
    if (kennung == "hoffnungsrunde")
        return "Redance";
    if (kennung == "endrunde")
        return "Final";
    const std::string zr = "zwischenrunde-";
    return kennung.starts_with(zr) ? "Intermediate round " + kennung.substr(zr.size())
                                   : englischerRundenname(planrundenName(kennung)); // Kleines Finale
}

std::string programmrundenName(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool generalLook, bool englisch)
{
    const std::string name = planrundenName(v, t, kennung, generalLook);
    if (!englisch)
        return name;
    if (name != planrundenName(kennung, generalLook))
        return englischerRundenname(name);
    if (!generalLook && kennung.starts_with("zwischenrunde-")) { // letzte vor der Endrunde: „Semi-final“ wie rundenNameEnglisch
        const auto runden = planrunden(v, t);
        const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == kennung; });
        if (r != runden.end() && r->rundenIndex >= 0)
            return rundenNameEnglisch(t, r->rundenIndex, regelnDesTurniers(v, t));
        if (r != runden.end() && r + 1 != runden.end() && phasentypDerArt((r + 1)->art) == Phasentyp::Platzierung)
            return englischerRundenname(name, true);
    }
    return programmrundenName(kennung, generalLook, true);
}

std::vector<std::string> programmtage(const Veranstaltung &v)
{
    std::set<std::string> tage;
    if (!v.zeitplan.veroeffentlichtUm.empty())
        for (const Zeitplantag &t : v.zeitplan.tage)
            if (std::any_of(t.positionen.begin(), t.positionen.end(),
                            [](const Zeitplanposition &p) { return !p.veroeffentlicht.empty(); }))
                tage.insert(t.tag);
    return {tage.begin(), tage.end()};
}

std::string programmtag(const Veranstaltung &v, const std::string &jetzt)
{
    const auto tage = programmtage(v);
    if (tage.empty())
        return {};
    const auto it = std::lower_bound(tage.begin(), tage.end(), laufenderTag(tage, jetzt));
    return it == tage.end() ? tage.back() : *it;
}

namespace {

// Programm eines Tages; am laufenden Tag mit Prognose
class Tagesprogramm
{
public:
    Tagesprogramm(const Veranstaltung &v, const std::string &tag, const std::string &laufend, const std::string &jetzt, bool englisch)
        : m_v(v), m_tag(tag), m_laufend(laufend), m_englisch(englisch), m_heute(tag == laufend), m_plan(berechneZeitplan(v)),
          m_prognose(m_heute ? berechnePrognose(v, tag, jetzt) : Zeitplanprognose{})
    {
    }

    bool heute() const { return m_heute; }

    Programmflaeche flaeche(const Zeitplantag &t, const std::string &name) const
    {
        Programmflaeche f{t.flaecheId, name, {}, false, 0};
        for (const Zeitplanposition &p : t.positionen) {
            const Planzeit *z = m_plan.zeit(p.id);
            // Vor dem Tag nur, was veröffentlicht ist. Am Tag selbst alles: Ein
            // nachträglich eingefügter Block belegt die Fläche schon in der Prognose.
            if (!z || z->ohneRunde || (p.veroeffentlicht.empty() && !m_heute))
                continue;
            f.punkte.push_back(punkt(p, *z));
        }
        // Vorgezogenes und Nachgeholtes steht dort, wo es wirklich liegt.
        std::stable_sort(f.punkte.begin(), f.punkte.end(), [](const Programmpunkt &a, const Programmpunkt &b) {
            return a.stand != b.stand && a.stand < b.stand;
        });
        for (const Flaechenverspaetung &x : m_prognose.flaechen)
            if (x.flaecheId == t.flaecheId) {
                f.verspaetungBekannt = x.bekannt;
                f.verspaetung = x.minuten;
            }
        return f;
    }

private:
    Programmpunkt punkt(const Zeitplanposition &p, const Planzeit &z) const
    {
        Programmpunkt x;
        x.positionId = p.id;
        x.turnierId = p.turnierId;
        x.geplant = p.veroeffentlicht;
        x.text = text(p, z);
        if (const Prognosezeit *l = m_prognose.zeit(p.id)) {
            x.stand = l->stand;
            x.start = l->start;
            x.ende = l->ende;
            x.geschaetzt = l->geschaetzt;
        } else {
            x.stand = m_tag < m_laufend ? Prognosezeit::Stand::Beendet : Prognosezeit::Stand::Kommt;
            x.start = x.geplant;
        }
        return x;
    }

    std::string text(const Zeitplanposition &p, const Planzeit &z) const
    {
        switch (p.art) {
        case Positionsart::FreierBlock: return blockTitel(p.titel, m_englisch);
        case Positionsart::Siegerehrung: return m_englisch ? "Prize-giving" : "Siegerehrung";
        case Positionsart::Runde: return rundenname(p, z);
        case Positionsart::Tanz:
            return rundenname(p, z) + " – "
                   + (z.taenze.empty() ? (m_englisch ? "Dance " : "Tanz ") + std::to_string(p.tanz + 1) : z.taenze.front());
        }
        return {};
    }

    std::string rundenname(const Zeitplanposition &p, const Planzeit &z) const
    {
        const auto x = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &u) { return u.id == p.turnierId; });
        return x == m_v.turniere.end() ? programmrundenName(p.runde, z.generalLook, m_englisch)
                                       : programmrundenName(m_v, *x, p.runde, z.generalLook, m_englisch);
    }

    const Veranstaltung &m_v;
    const std::string &m_tag;
    std::string m_laufend;
    bool m_englisch;
    bool m_heute;
    Zeitplanrechnung m_plan;
    Zeitplanprognose m_prognose;
};

} // namespace

Programm berechneProgramm(const Veranstaltung &v, const std::string &tag, const std::string &jetzt, bool englisch,
                          int flaecheId)
{
    Programm pr;
    const auto tage = programmtage(v);
    if (std::find(tage.begin(), tage.end(), tag) == tage.end())
        return pr;
    pr.tag = tag;
    const Tagesprogramm programm(v, tag, laufenderTag(tage, jetzt), jetzt, englisch);
    pr.prognose = programm.heute();

    auto fuelle = [&](const Zeitplantag &t, const std::string &name) {
        if (t.tag != tag || (flaecheId != 0 && t.flaecheId != flaecheId))
            return;
        if (Programmflaeche f = programm.flaeche(t, name); !f.punkte.empty())
            pr.flaechen.push_back(std::move(f));
    };
    // Reihenfolge der Flächen wie in den Stammdaten, „ohne Fläche“ zuletzt.
    for (const Flaeche &fl : v.flaechen)
        for (const Zeitplantag &t : v.zeitplan.tage)
            if (t.flaecheId == fl.id)
                fuelle(t, fl.kuerzel);
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (std::none_of(v.flaechen.begin(), v.flaechen.end(), [&](const Flaeche &fl) { return fl.id == t.flaecheId; }))
            fuelle(t, {});
    return pr;
}

std::vector<std::string> gueltigeHinweise(const Veranstaltung &v, const std::string &jetzt, bool englisch)
{
    std::vector<std::string> l;
    for (const Zeitplanhinweis &h : v.zeitplan.hinweise)
        if (!h.text.empty() && (h.bis.empty() || jetzt.substr(0, 16) < h.bis.substr(0, 16)))
            l.push_back(englisch && !h.textEn.empty() ? h.textEn : h.text);
    return l;
}

} // namespace tz

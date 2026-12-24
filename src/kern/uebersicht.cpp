#include "uebersicht.h"

#include "stammdaten.h"
#include "startgeld.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>

namespace tz {

Anteil checkinStand(const Turnier &t)
{
    Anteil a;
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet)
            continue;
        ++a.gesamt;
        a.fertig += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
    }
    return a;
}

Anteil zettelStand(const Turnier &t)
{
    if (t.runden.empty())
        return {};
    const Runde &r = t.runden.back();
    const std::vector<int> &richter = effektiveWertungsrichter(t, r);
    Anteil a{0, static_cast<int>(richter.size())};
    for (int id : richter)
        a.fertig += std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) != r.erfassteZettel.end() ? 1 : 0;
    return a;
}

bool minutenZwischen(const std::string &a, const std::string &b, int *minuten)
{
    auto lies = [](const std::string &s, std::chrono::sys_time<std::chrono::minutes> *z) {
        int j = 0, m = 0, t = 0, h = 0, min = 0;
        if (std::sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d", &j, &m, &t, &h, &min) != 5)
            return false;
        const std::chrono::year_month_day d{std::chrono::year(j), std::chrono::month(static_cast<unsigned>(m)),
                                            std::chrono::day(static_cast<unsigned>(t))};
        if (!d.ok() || h < 0 || h > 23 || min < 0 || min > 59)
            return false;
        *z = std::chrono::sys_days(d) + std::chrono::hours(h) + std::chrono::minutes(min);
        return true;
    };
    std::chrono::sys_time<std::chrono::minutes> von, bis;
    if (!lies(a, &von) || !lies(b, &bis))
        return false;
    *minuten = static_cast<int>((bis - von).count());
    return true;
}

Uebersicht berechneUebersicht(const Veranstaltung &v, const Uebersichtsfilter &f)
{
    Uebersicht u;
    std::set<int> flaechen, starter, richter;
    std::set<std::string> vereine;
    std::map<std::string, int> jeVerein;
    std::map<int, Standgruppe> jeFlaeche;
    std::string letzterBeginn;
    for (const Flaeche &fl : v.flaechen)
        flaechen.insert(fl.id);
    const Startgeldabrechnung geld = berechneStartgeld(v);

    for (const auto &[tag, indizes] : turniereNachTagen(v)) {
        if (!f.tag.empty() && tag != f.tag)
            continue;
        Standgruppe tagesstand;
        tagesstand.tag = tag;
        for (int i : indizes) {
            const Turnier &t = v.turniere[static_cast<size_t>(i)];
            const int flaeche = flaechen.contains(t.flaecheId) ? t.flaecheId : 0;
            if (f.flaecheId >= 0 && flaeche != f.flaecheId)
                continue;
            const Turnierzustand z = turnierstand(t).zustand;
            if (z == Turnierzustand::Ausgefallen) {
                ++u.ausgefallen;
                continue;
            }
            u.turniere.push_back(i);
            Standgruppe &fs = jeFlaeche[flaeche];
            fs.flaecheId = flaeche;
            if (z == Turnierzustand::Abgeschlossen) {
                ++u.erledigt, ++fs.erledigt, ++tagesstand.erledigt;
            } else if (z == Turnierzustand::Laeuft) {
                u.laufende.push_back(i);
                ++fs.laufen, ++tagesstand.laufen;
            } else {
                u.naechste.push_back(i);
                ++fs.offen, ++tagesstand.offen;
            }

            const Anteil da = checkinStand(t);
            u.starts += da.gesamt;
            u.eingecheckt.fertig += da.fertig;
            for (const Meldung &m : t.meldungen) {
                if (m.status == Meldestatus::Abgemeldet)
                    continue;
                u.nachmeldungen += m.status == Meldestatus::Nachgemeldet ? 1 : 0;
                starter.insert(m.starterId);
                const Starter *s = findeStarter(v, m.starterId);
                if (s && !s->verein.name.empty()) {
                    vereine.insert(s->verein.name);
                    ++jeVerein[s->verein.name];
                }
            }
            richter.insert(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end());
            u.mitUhrzeit.fertig += t.uhrzeit.empty() ? 0 : 1;
            u.mitFlaeche.fertig += flaeche != 0 ? 1 : 0;
            u.mitMeldungen.fertig += da.gesamt > 0 ? 1 : 0;
            u.mitWertungsgericht.fertig += t.wertungsrichterIds.empty() ? 0 : 1;
            u.mitTurnierleiter.fertig += t.rollen.turnierleiterId > 0 ? 1 : 0;
            const StartgeldTurnier &g = geld.turniere[static_cast<size_t>(i)];
            u.startgeldSoll += g.soll;
            u.startgeldOffen += g.offen;

            int minuten = 0;
            if (!t.uhrzeit.empty() && t.ablauf.beginn > letzterBeginn
                && minutenZwischen(tag + "T" + t.uhrzeit, t.ablauf.beginn, &minuten)) {
                letzterBeginn = t.ablauf.beginn;
                // Beginn an einem anderen Tag (nachgetragen, Probe): keine Aussage zum Zeitplan.
                u.zeitplanBekannt = t.ablauf.beginn.substr(0, 10) == tag;
                u.verspaetung = u.zeitplanBekannt ? minuten : 0;
            }
        }
        if (tagesstand.gesamt() > 0)
            u.jeTag.push_back(tagesstand);
    }

    u.starter = static_cast<int>(starter.size());
    u.vereine = static_cast<int>(vereine.size());
    u.wertungsrichter = static_cast<int>(richter.size());
    u.eingecheckt.gesamt = u.starts;
    for (Anteil *a : {&u.mitUhrzeit, &u.mitFlaeche, &u.mitMeldungen, &u.mitWertungsgericht, &u.mitTurnierleiter})
        a->gesamt = static_cast<int>(u.turniere.size());
    u.startsJeVerein.assign(jeVerein.begin(), jeVerein.end());
    std::stable_sort(u.startsJeVerein.begin(), u.startsJeVerein.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const Flaeche &fl : v.flaechen) // Reihenfolge der Flächenliste
        if (const auto it = jeFlaeche.find(fl.id); it != jeFlaeche.end())
            u.jeFlaeche.push_back(it->second);
    if (const auto it = jeFlaeche.find(0); it != jeFlaeche.end())
        u.jeFlaeche.push_back(it->second);
    return u;
}

} // namespace tz

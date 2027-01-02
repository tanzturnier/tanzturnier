#include "uebersicht.h"

#include "ajs.h"
#include "auswertung.h"
#include "kombiniert.h"
#include "stammdaten.h"
#include "startgeld.h"
#include "verfahren.h"
#include "zeitplan.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>

namespace tz {

Checkinstand checkinStand(const Turnier &t)
{
    Checkinstand a;
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet)
            continue;
        ++a.gesamt;
        a.fertig += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
        a.fehlen += m.anwesenheit == Anwesenheit::FehltEntschuldigt || m.anwesenheit == Anwesenheit::FehltUnentschuldigt ? 1 : 0;
    }
    return a;
}

namespace {

Wertungsstand zettelstand(Wertungsstand::Art art, const std::vector<int> &richter, const std::vector<int> &erfasst)
{
    Wertungsstand a;
    a.art = art;
    a.gesamt = static_cast<int>(richter.size());
    a.fertig = static_cast<int>(std::count_if(richter.begin(), richter.end(), [&](int id) {
        return std::find(erfasst.begin(), erfasst.end(), id) != erfasst.end();
    }));
    return a;
}

bool hatWertungen(const Runde &r)
{
    return std::any_of(r.wertungen.begin(), r.wertungen.end(), [](const auto &tanz) {
        return std::any_of(tanz.begin(), tanz.end(), [](const auto &zeile) {
            return std::any_of(zeile.begin(), zeile.end(), [](int w) { return w != 0; });
        });
    });
}

} // namespace

Wertungsstand wertungsStand(const Turnier &t)
{
    using Art = Wertungsstand::Art;
    Wertungsstand a;
    if (t.runden.empty())
        return a;
    for (const Stichrunde &s : t.stichrunden) {
        if (s.nachRunde != static_cast<int>(t.runden.size()) - 1)
            continue;
        a = zettelstand(Art::Stichrunde, s.wertungsrichterIds.empty() ? t.wertungsrichterIds : s.wertungsrichterIds, s.erfassteZettel);
        if (!a.vollstaendig())
            return a;
    }
    const Runde &r = t.runden.back();
    if (istAjsRunde(r)) {
        a.art = Art::Ajs;
        if (pruefeAjsFestlegung(t, r).empty()) { // sonst ist die Zahl der Zettel noch offen
            const AjsZettelstand z = ajsZettelstandDerRunde(t, r);
            a.gesamt = z.soll;
            a.fertig = z.ist;
        }
        return a;
    }
    if (r.eingabeart == Eingabeart::Kreuzsumme && erfassungsart(r) == Erfassungsart::Kreuze) {
        a.art = Art::Kreuzsummen;
        a.gesamt = static_cast<int>(r.startnummern.size());
        a.fertig = 0;
        for (size_t i = 0; i < r.startnummern.size(); ++i)
            a.fertig += i < r.kreuzsummen.size() && r.kreuzsummen[i] >= 0 ? 1 : 0;
        return a;
    }
    if (erfassungsart(r) == Erfassungsart::Plaetze) { // folgt aus den Plätzen, kein Vermerk nötig
        const auto &wr = effektiveWertungsrichter(t, r);
        a.art = Art::Zettel;
        a.gesamt = static_cast<int>(wr.size());
        a.fertig = static_cast<int>(std::count_if(wr.begin(), wr.end(), [&](int id) { return zettelErfasst(t, r, id); }));
        return a;
    }
    a = zettelstand(Art::Zettel, effektiveWertungsrichter(t, r), r.erfassteZettel);
    if (!r.zettelstandBekannt && r.erfassteZettel.empty() && hatWertungen(r)) {
        a.art = Art::Unbekannt;
        a.gesamt = 0;
    }
    return a;
}

bool zeitpunktInSekunden(const std::string &s, long long *sekunden)
{
    int j = 0, m = 0, t = 0, h = 0, min = 0, sek = 0;
    if (std::sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &j, &m, &t, &h, &min, &sek) < 5)
        return false;
    const std::chrono::year_month_day d{std::chrono::year(j), std::chrono::month(static_cast<unsigned>(m)),
                                        std::chrono::day(static_cast<unsigned>(t))};
    if (!d.ok() || h < 0 || h > 23 || min < 0 || min > 59)
        return false;
    *sekunden = std::chrono::sys_days(d).time_since_epoch().count() * 86400LL + h * 3600 + min * 60
                + std::clamp(sek, 0, 59);
    return true;
}

bool minutenZwischen(const std::string &a, const std::string &b, int *minuten)
{
    long long von = 0, bis = 0;
    if (!zeitpunktInSekunden(a, &von) || !zeitpunktInSekunden(b, &bis))
        return false;
    // Ganze Minuten der Uhrzeit, Sekunden zählen nicht mit.
    auto abgerundet = [](long long s) { return s - ((s % 60) + 60) % 60; };
    *minuten = static_cast<int>((abgerundet(bis) - abgerundet(von)) / 60);
    return true;
}

namespace {

class Uebersichtsrechnung
{
public:
    Uebersichtsrechnung(const Veranstaltung &v, const Uebersichtsfilter &f, const std::string &jetzt)
        : m_v(v), m_f(f), m_jetzt(jetzt), m_geld(berechneStartgeld(v))
    {
        for (const Flaeche &fl : v.flaechen)
            m_flaechen.insert(fl.id);
    }

    Uebersicht rechne()
    {
        for (const auto &[tag, indizes] : turniereNachTagen(m_v)) {
            if (!m_f.tag.empty() && tag != m_f.tag)
                continue;
            Standgruppe tagesstand;
            tagesstand.tag = tag;
            for (int i : indizes)
                zaehleTurnier(i, tagesstand);
            if (tagesstand.gesamt() > 0)
                m_u.jeTag.push_back(tagesstand);
        }
        verspaetungNachUhrzeiten(verspaetungNachZeitplan());
        fasseZusammen();
        return std::move(m_u);
    }

private:
    struct Flaechenplan {
        std::string beginn; // zuletzt begonnenes Turnier
        int verspaetung = 0;
        int faellig = 0;    // ältestes fälliges Turnier, Minuten
        int faelligesTurnier = -1;
    };

    int bekannteFlaeche(int id) const { return m_flaechen.contains(id) ? id : 0; }

    void zaehleTurnier(int i, Standgruppe &tagesstand)
    {
        const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
        const int flaeche = bekannteFlaeche(t.flaecheId);
        if (m_f.flaecheId >= 0 && flaeche != m_f.flaecheId)
            return;
        const Turnierzustand z = zustandImAblauf(m_v, t);
        Standgruppe &fs = m_jeFlaeche[flaeche];
        fs.flaecheId = flaeche;
        if (z == Turnierzustand::Ausgefallen) {
            ++m_u.ausgefallen, ++fs.ausgefallen, ++tagesstand.ausgefallen;
            return;
        }
        zaehleZustand(i, z, fs, tagesstand);
        const StartgeldTurnier &g = m_geld.turniere[static_cast<size_t>(i)]; // auch mitgeführte: Ihre Paare schulden ihr Startgeld
        m_u.startgeldSoll += g.soll;
        m_u.startgeldOffen += g.offen;
        if (fuehrendesTurnier(m_v, t))
            return;
        m_u.turniere.push_back(i);
        zaehleMeldungen(t);
        zaehleAngaben(i, flaeche);
        if (!t.uhrzeit.empty())
            vergleicheUhrzeit(i, z, tagesstand.tag, m_plaene[flaeche]);
    }

    void zaehleZustand(int i, Turnierzustand z, Standgruppe &fs, Standgruppe &tagesstand)
    {
        const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
        const Turnier *f = fuehrendesTurnier(m_v, t); // getanzt wird im führenden
        if (z == Turnierzustand::Abgeschlossen) {
            // R2-UX-4: Ohne Turnierende ist ein Turnier noch nicht erledigt, auch nicht das mitgeführte.
            if (turnierstand(f ? *f : t).zustand == Turnierzustand::Laeuft) {
                ++m_u.unfertig, ++fs.ohneTurnierende, ++tagesstand.ohneTurnierende;
                if (!f)
                    m_u.ohneTurnierende.push_back(i);
            } else {
                ++m_u.erledigt, ++fs.erledigt, ++tagesstand.erledigt;
            }
        } else if (z == Turnierzustand::Laeuft) {
            ++m_u.laufen, ++fs.laufen, ++tagesstand.laufen;
            if (!f)
                m_u.laufende.push_back(i);
        } else {
            ++m_u.offen, ++fs.offen, ++tagesstand.offen;
            if (!f)
                m_u.naechste.push_back(i);
        }
    }

    void zaehleMeldungen(const Turnier &t)
    {
        const Checkinstand da = checkinStand(t);
        m_u.starts += da.gesamt;
        m_u.eingecheckt.fertig += da.fertig;
        m_u.eingecheckt.fehlen += da.fehlen;
        for (const Meldung &m : t.meldungen) {
            if (m.status == Meldestatus::Abgemeldet)
                continue;
            m_u.nachmeldungen += m.status == Meldestatus::Nachgemeldet ? 1 : 0;
            m_starter.insert(m.starterId);
            const Starter *s = findeStarter(m_v, m.starterId);
            if (s && !s->verein.name.empty())
                ++m_jeVerein[s->verein.name];
        }
        m_richter.insert(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end());
    }

    void zaehleAngaben(int i, int flaeche)
    {
        const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
        const auto angabe = [i](Angabe &a, bool da) {
            ++a.gesamt;
            if (da)
                ++a.fertig;
            else
                a.fehlt.push_back(i);
        };
        angabe(m_u.mitUhrzeit, !t.uhrzeit.empty());
        angabe(m_u.mitFlaeche, flaeche != 0);
        angabe(m_u.mitMeldungen, checkinStand(t).gesamt > 0);
        angabe(m_u.mitWertungsgericht, t.wertungsrichterIds.size() >= 3); // wie die Prüfung vor dem Start
        angabe(m_u.mitTurnierleiter, t.rollen.turnierleiterId > 0);
    }

    void vergleicheUhrzeit(int i, Turnierzustand z, const std::string &tag, Flaechenplan &p) const
    {
        const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
        int minuten = 0;
        const std::string geplant = tag + "T" + t.uhrzeit;
        const bool getanzt = !t.runden.empty() || z == Turnierzustand::Abgeschlossen;
        if (getanzt) {
            // Beginn an einem anderen Tag (nachgetragen, Probe): keine Aussage zum Zeitplan.
            if (t.ablauf.beginn > p.beginn && t.ablauf.beginn.substr(0, 10) == tag
                && minutenZwischen(geplant, t.ablauf.beginn, &minuten)) {
                p.beginn = t.ablauf.beginn;
                p.verspaetung = std::max(minuten, 0);
            }
        } else if (m_jetzt.substr(0, 10) == tag && minutenZwischen(geplant, m_jetzt, &minuten) && minuten > p.faellig) {
            p.faellig = minuten;
            p.faelligesTurnier = i;
        }
    }

    // Geplante Flächen des Tages: Der Zeitplan weiß es genauer als die Uhrzeiten der Turniere.
    std::set<int> verspaetungNachZeitplan()
    {
        const std::string plantag = !m_f.tag.empty() ? m_f.tag : m_jetzt.substr(0, 10);
        std::set<int> imPlan;
        if (m_jetzt.empty() || m_v.zeitplan.veroeffentlichtUm.empty())
            return imPlan;
        for (const Zeitplantag &t : m_v.zeitplan.tage)
            if (t.tag == plantag && std::any_of(t.positionen.begin(), t.positionen.end(),
                                                [](const Zeitplanposition &p) { return !p.veroeffentlicht.empty(); }))
                imPlan.insert(bekannteFlaeche(t.flaecheId));
        for (const Flaechenverspaetung &x : berechnePrognose(m_v, plantag, m_jetzt).flaechen) {
            const int flaeche = bekannteFlaeche(x.flaecheId);
            if (!x.bekannt || (m_f.flaecheId >= 0 && flaeche != m_f.flaecheId) || (m_u.zeitplanBekannt && x.minuten <= m_u.verspaetung))
                continue;
            m_u.zeitplanBekannt = m_u.verspaetungAusZeitplan = true;
            m_u.verspaetung = x.minuten;
            m_u.verspaetungFlaeche = flaeche;
        }
        return imPlan;
    }

    void verspaetungNachUhrzeiten(const std::set<int> &imPlan)
    {
        for (const auto &[flaeche, p] : m_plaene) {
            if (imPlan.contains(flaeche))
                continue;
            const bool faellig = p.faelligesTurnier >= 0 && p.faellig > p.verspaetung;
            if (p.beginn.empty() && !faellig)
                continue;
            const int m = faellig ? p.faellig : p.verspaetung;
            if (!m_u.zeitplanBekannt || m > m_u.verspaetung) {
                m_u.verspaetung = m;
                m_u.verspaetungFlaeche = flaeche;
                m_u.verspaetungAusZeitplan = false;
                m_u.faelligesTurnier = faellig ? p.faelligesTurnier : -1;
            }
            m_u.zeitplanBekannt = true;
        }
    }

    void fasseZusammen()
    {
        m_u.starter = static_cast<int>(m_starter.size());
        m_u.vereine = static_cast<int>(m_jeVerein.size());
        m_u.wertungsrichter = static_cast<int>(m_richter.size());
        m_u.eingecheckt.gesamt = m_u.starts;
        m_u.startsJeVerein.assign(m_jeVerein.begin(), m_jeVerein.end());
        std::stable_sort(m_u.startsJeVerein.begin(), m_u.startsJeVerein.end(),
                         [](const auto &a, const auto &b) { return a.second > b.second; });
        for (const Flaeche &fl : m_v.flaechen) // Reihenfolge der Flächenliste
            if (const auto it = m_jeFlaeche.find(fl.id); it != m_jeFlaeche.end() && it->second.gesamt() > 0)
                m_u.jeFlaeche.push_back(it->second);
        if (const auto it = m_jeFlaeche.find(0); it != m_jeFlaeche.end() && it->second.gesamt() > 0)
            m_u.jeFlaeche.push_back(it->second);
    }

    const Veranstaltung &m_v;
    const Uebersichtsfilter &m_f;
    const std::string &m_jetzt;
    const Startgeldabrechnung m_geld;
    Uebersicht m_u;
    std::set<int> m_flaechen, m_starter, m_richter;
    std::map<std::string, int> m_jeVerein;
    std::map<int, Standgruppe> m_jeFlaeche;
    std::map<int, Flaechenplan> m_plaene;
};

} // namespace

Uebersicht berechneUebersicht(const Veranstaltung &v, const Uebersichtsfilter &f, const std::string &jetzt)
{
    return Uebersichtsrechnung(v, f, jetzt).rechne();
}

} // namespace tz

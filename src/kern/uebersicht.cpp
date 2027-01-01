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

Wertungsstand wertungsStand(const Turnier &t)
{
    using Art = Wertungsstand::Art;
    Wertungsstand a;
    if (t.runden.empty())
        return a;
    auto zettel = [&a](Art art, const std::vector<int> &richter, const std::vector<int> &erfasst) {
        a.art = art;
        a.gesamt = static_cast<int>(richter.size());
        a.fertig = static_cast<int>(std::count_if(richter.begin(), richter.end(), [&](int id) {
            return std::find(erfasst.begin(), erfasst.end(), id) != erfasst.end();
        }));
    };
    for (const Stichrunde &s : t.stichrunden) {
        if (s.nachRunde != static_cast<int>(t.runden.size()) - 1)
            continue;
        zettel(Art::Stichrunde, s.wertungsrichterIds.empty() ? t.wertungsrichterIds : s.wertungsrichterIds, s.erfassteZettel);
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
    zettel(Art::Zettel, effektiveWertungsrichter(t, r), r.erfassteZettel);
    if (!r.zettelstandBekannt && r.erfassteZettel.empty())
        for (const auto &tanz : r.wertungen)
            for (const auto &zeile : tanz)
                if (std::any_of(zeile.begin(), zeile.end(), [](int w) { return w != 0; })) {
                    a.art = Art::Unbekannt;
                    a.gesamt = 0;
                    return a;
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

Uebersicht berechneUebersicht(const Veranstaltung &v, const Uebersichtsfilter &f, const std::string &jetzt)
{
    Uebersicht u;
    std::set<int> flaechen, starter, richter;
    std::set<std::string> vereine;
    std::map<std::string, int> jeVerein;
    std::map<int, Standgruppe> jeFlaeche;
    struct Flaechenplan {
        std::string beginn; // zuletzt begonnenes Turnier
        int verspaetung = 0;
        int faellig = 0;    // ältestes fälliges Turnier, Minuten
        int faelligesTurnier = -1;
    };
    std::map<int, Flaechenplan> plaene;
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
            const Turnierzustand z = zustandImAblauf(v, t);
            if (z == Turnierzustand::Ausgefallen) {
                ++u.ausgefallen, ++jeFlaeche[flaeche].ausgefallen, ++tagesstand.ausgefallen;
                jeFlaeche[flaeche].flaecheId = flaeche;
                continue;
            }
            Standgruppe &fs = jeFlaeche[flaeche];
            fs.flaecheId = flaeche;
            const bool mitgefuehrt = fuehrendesTurnier(v, t) != nullptr; // getanzt wird im führenden
            if (z == Turnierzustand::Abgeschlossen) {
                // R2-UX-4: Ohne Turnierende ist ein Turnier noch nicht erledigt, auch nicht das mitgeführte.
                const Turnier *f = fuehrendesTurnier(v, t);
                if (turnierstand(f ? *f : t).zustand == Turnierzustand::Laeuft) {
                    ++u.unfertig, ++fs.ohneTurnierende, ++tagesstand.ohneTurnierende;
                    if (!mitgefuehrt)
                        u.ohneTurnierende.push_back(i);
                } else {
                    ++u.erledigt, ++fs.erledigt, ++tagesstand.erledigt;
                }
            } else if (z == Turnierzustand::Laeuft) {
                ++u.laufen, ++fs.laufen, ++tagesstand.laufen;
                if (!mitgefuehrt)
                    u.laufende.push_back(i);
            } else {
                ++u.offen, ++fs.offen, ++tagesstand.offen;
                if (!mitgefuehrt)
                    u.naechste.push_back(i);
            }
            const StartgeldTurnier &g = geld.turniere[static_cast<size_t>(i)]; // auch mitgeführte: Ihre Paare schulden ihr Startgeld
            u.startgeldSoll += g.soll;
            u.startgeldOffen += g.offen;
            if (mitgefuehrt)
                continue;
            u.turniere.push_back(i);

            const Checkinstand da = checkinStand(t);
            u.starts += da.gesamt;
            u.eingecheckt.fertig += da.fertig;
            u.eingecheckt.fehlen += da.fehlen;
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
            auto angabe = [i](Angabe &a, bool da) {
                ++a.gesamt;
                if (da)
                    ++a.fertig;
                else
                    a.fehlt.push_back(i);
            };
            angabe(u.mitUhrzeit, !t.uhrzeit.empty());
            angabe(u.mitFlaeche, flaeche != 0);
            angabe(u.mitMeldungen, da.gesamt > 0);
            angabe(u.mitWertungsgericht, t.wertungsrichterIds.size() >= 3); // wie die Prüfung vor dem Start
            angabe(u.mitTurnierleiter, t.rollen.turnierleiterId > 0);

            int minuten = 0;
            Flaechenplan &p = plaene[flaeche];
            if (t.uhrzeit.empty())
                continue;
            const std::string geplant = tag + "T" + t.uhrzeit;
            const bool getanzt = !t.runden.empty() || z == Turnierzustand::Abgeschlossen;
            if (getanzt) {
                // Beginn an einem anderen Tag (nachgetragen, Probe): keine Aussage zum Zeitplan.
                if (t.ablauf.beginn > p.beginn && t.ablauf.beginn.substr(0, 10) == tag
                    && minutenZwischen(geplant, t.ablauf.beginn, &minuten)) {
                    p.beginn = t.ablauf.beginn;
                    p.verspaetung = std::max(minuten, 0);
                }
            } else if (jetzt.substr(0, 10) == tag && minutenZwischen(geplant, jetzt, &minuten) && minuten > p.faellig) {
                p.faellig = minuten;
                p.faelligesTurnier = i;
            }
        }
        if (tagesstand.gesamt() > 0)
            u.jeTag.push_back(tagesstand);
    }

    // Geplante Flächen des Tages: Der Zeitplan weiß es genauer als die Uhrzeiten der Turniere.
    const std::string plantag = !f.tag.empty() ? f.tag : jetzt.substr(0, 10);
    std::set<int> imPlan;
    if (!jetzt.empty() && !v.zeitplan.veroeffentlichtUm.empty()) {
        for (const Zeitplantag &t : v.zeitplan.tage)
            if (t.tag == plantag && std::any_of(t.positionen.begin(), t.positionen.end(),
                                                [](const Zeitplanposition &p) { return !p.veroeffentlicht.empty(); }))
                imPlan.insert(flaechen.contains(t.flaecheId) ? t.flaecheId : 0);
        for (const Flaechenverspaetung &x : berechnePrognose(v, plantag, jetzt).flaechen) {
            const int flaeche = flaechen.contains(x.flaecheId) ? x.flaecheId : 0;
            if (!x.bekannt || (f.flaecheId >= 0 && flaeche != f.flaecheId) || (u.zeitplanBekannt && x.minuten <= u.verspaetung))
                continue;
            u.zeitplanBekannt = u.verspaetungAusZeitplan = true;
            u.verspaetung = x.minuten;
            u.verspaetungFlaeche = flaeche;
        }
    }
    for (const auto &[flaeche, p] : plaene) {
        if (imPlan.contains(flaeche))
            continue;
        const bool faellig = p.faelligesTurnier >= 0 && p.faellig > p.verspaetung;
        if (p.beginn.empty() && !faellig)
            continue;
        const int m = faellig ? p.faellig : p.verspaetung;
        if (!u.zeitplanBekannt || m > u.verspaetung) {
            u.verspaetung = m;
            u.verspaetungFlaeche = flaeche;
            u.verspaetungAusZeitplan = false;
            u.faelligesTurnier = faellig ? p.faelligesTurnier : -1;
        }
        u.zeitplanBekannt = true;
    }
    u.starter = static_cast<int>(starter.size());
    u.vereine = static_cast<int>(vereine.size());
    u.wertungsrichter = static_cast<int>(richter.size());
    u.eingecheckt.gesamt = u.starts;
    u.startsJeVerein.assign(jeVerein.begin(), jeVerein.end());
    std::stable_sort(u.startsJeVerein.begin(), u.startsJeVerein.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const Flaeche &fl : v.flaechen) // Reihenfolge der Flächenliste
        if (const auto it = jeFlaeche.find(fl.id); it != jeFlaeche.end() && it->second.gesamt() > 0)
            u.jeFlaeche.push_back(it->second);
    if (const auto it = jeFlaeche.find(0); it != jeFlaeche.end() && it->second.gesamt() > 0)
        u.jeFlaeche.push_back(it->second);
    return u;
}

} // namespace tz

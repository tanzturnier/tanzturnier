#include "startnummern.h"

#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

namespace {

bool wdsfMeldung(const Veranstaltung &v, const Turnier &t, const Meldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return false;
    if (verbandDesTurniers(t) == Verband::WDSF)
        return true;
    // Kombiniertes Turnier: Die Meldung steht im führenden Turnier.
    return m.ursprungTurnierId != 0 && std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
               return x.id == m.ursprungTurnierId && verbandDesTurniers(x) == Verband::WDSF;
           });
}

void ersetzeInRunden(Turnier &t, int alt, int neu)
{
    if (alt == neu)
        return;
    for (Runde &r : t.runden) {
        std::replace(r.startnummern.begin(), r.startnummern.end(), alt, neu);
        // Die gespeicherte Auslosung trägt dieselben Nummern.
        for (auto &tanz : r.auslosung.gruppen)
            for (auto &gruppe : tanz)
                std::replace(gruppe.begin(), gruppe.end(), alt, neu);
        for (auto &a : r.ausfaelle)
            a.startnummer = a.startnummer == alt ? neu : a.startnummer;
        for (auto &l : r.lifts)
            l.startnummer = l.startnummer == alt ? neu : l.startnummer;
    }
    for (Stichrunde &s : t.stichrunden)
        std::replace(s.startnummern.begin(), s.startnummern.end(), alt, neu);
}

bool imWdsfBereich(int nummer) { return nummer >= kWdsfStartnummerVon && nummer <= kWdsfStartnummerBis; }

// Tanzt im Nummernkreis von `t` jemand dieser Art ein WDSF-Turnier?
bool kreisHatWdsf(const Veranstaltung &v, const Turnier &t, StarterArt art)
{
    for (const Turnier &x : v.turniere) {
        if (!gleicherNummernkreis(v, x, t))
            continue;
        for (const Meldung &m : x.meldungen)
            if (wdsfMeldung(v, x, m))
                if (const Starter *s = findeStarter(v, m.starterId); s && s->art == art)
                    return true;
    }
    return false;
}

void nimmAuf(Nummernbereich &b, int nummer)
{
    b.von = b.anzahl == 0 ? nummer : std::min(b.von, nummer);
    b.bis = std::max(b.bis, nummer);
    ++b.anzahl;
}

} // namespace

std::string nummerntag(const Veranstaltung &v, const Turnier &t)
{
    return (t.datum.empty() ? v.datumVon : t.datum).substr(0, 10);
}

bool gleicherNummernkreis(const Veranstaltung &v, const Turnier &a, const Turnier &b)
{
    switch (v.startnummernModus) {
    case StartnummernModus::Einheitlich: return true;
    case StartnummernModus::JeTag: return nummerntag(v, a) == nummerntag(v, b);
    case StartnummernModus::JeTurnier: break;
    }
    return &a == &b;
}

bool tanztWdsfTurnier(const Veranstaltung &v, const Turnier &t, int starterId)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        return m && wdsfMeldung(v, x, *m);
    });
}

bool startnummerFrei(const Veranstaltung &v, const Turnier &t, int nummer, int starterId, std::optional<StarterArt> art)
{
    if (nummer <= 0)
        return false;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == nummer && m.starterId != starterId)
            return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return true;
    if (!art)
        if (const Starter *s = findeStarter(v, starterId))
            art = s->art;
    // Andere Art, anderer Nummernkreis; im Zweifel belegt.
    const auto andereArt = [&](const Starter *s) { return art && s && s->art != *art; };
    for (const Turnier &x : v.turniere) {
        if (!gleicherNummernkreis(v, x, t))
            continue;
        for (const Meldung &m : x.meldungen)
            if (m.startnummer == nummer && m.starterId != starterId
                && (!andereArt(findeStarter(v, m.starterId)) || meldungVon(x, starterId)))
                return false;
    }
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        for (const Starter &s : v.starter)
            if (s.globaleNummer == nummer && s.id != starterId && !andereArt(&s))
                return false;
    return true;
}

bool starterartMoeglich(const Veranstaltung &v, int starterId, StarterArt art)
{
    for (const Turnier &t : v.turniere)
        if (const Meldung *m = meldungVon(t, starterId);
            m && m->startnummer > 0 && !startnummerFrei(v, t, m->startnummer, starterId, art))
            return false;
    const Starter *s = findeStarter(v, starterId);
    return !s || v.startnummernModus != StartnummernModus::Einheitlich || s->globaleNummer <= 0
           || startnummerFrei(v, Turnier{}, s->globaleNummer, starterId, art);
}

bool brauchtNeueNummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Starter *s = findeStarter(v, starterId);
        s && v.startnummernModus == StartnummernModus::Einheitlich && s->globaleNummer > 0)
        return false;
    return std::none_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        return m && m->startnummer > 0;
    });
}

int naechsteStartnummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Meldung *m = meldungVon(t, starterId); m && m->startnummer > 0)
        return m->startnummer;
    const bool einheitlich = v.startnummernModus == StartnummernModus::Einheitlich;
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;
    const Starter *starter = findeStarter(v, starterId);
    if (starter && einheitlich && starter->globaleNummer > 0 && startnummerFrei(v, t, starter->globaleNummer, starterId))
        return starter->globaleNummer;
    if (!jeTurnier)
        for (const Turnier &x : v.turniere)
            if (const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
                m && m->startnummer > 0 && startnummerFrei(v, t, m->startnummer, starterId))
                return m->startnummer;

    // Vergebene Nummern des eigenen Kreises; im Turnier selbst zählen alle.
    const StarterArt art = starter ? starter->art : StarterArt::Paar;
    std::set<int> vergeben;
    const auto eigeneArt = [&](int id) {
        const Starter *s = findeStarter(v, id);
        return !s || s->art == art;
    };
    for (const Meldung &m : t.meldungen)
        vergeben.insert(m.startnummer);
    if (!jeTurnier)
        for (const Turnier &x : v.turniere)
            if (gleicherNummernkreis(v, x, t))
                for (const Meldung &m : x.meldungen)
                    if (eigeneArt(m.starterId))
                        vergeben.insert(m.startnummer);
    if (einheitlich)
        for (const Starter &s : v.starter)
            if (s.art == art)
                vergeben.insert(s.globaleNummer);

    // Hinter der höchsten Nummer des Bereichs, sonst in die erste Lücke; 0 = Bereich voll.
    const auto freiIn = [&](int von, int bis) {
        const auto nach = vergeben.upper_bound(bis);
        const int hoechste = nach == vergeben.begin() ? 0 : *std::prev(nach);
        for (int n = std::max(von, hoechste + 1); n <= bis; ++n)
            if (startnummerFrei(v, t, n, starterId))
                return n;
        for (int n = von; n <= bis; ++n)
            if (!vergeben.count(n) && startnummerFrei(v, t, n, starterId))
                return n;
        return 0;
    };
    const bool wdsf = verbandDesTurniers(t) == Verband::WDSF || tanztWdsfTurnier(v, t, starterId);
    const bool getrennt = v.startnummernWdsfZuerst && !jeTurnier;
    if (wdsf) {
        if (getrennt && v.startnummernUebrigeAb > kWdsfStartnummerVon && v.startnummernUebrigeAb <= kWdsfStartnummerBis)
            if (const int n = freiIn(kWdsfStartnummerVon, v.startnummernUebrigeAb - 1))
                return n;
        if (const int n = freiIn(kWdsfStartnummerVon, kWdsfStartnummerBis))
            return n;
    }
    const int ab = getrennt && kreisHatWdsf(v, t, art) ? v.startnummernUebrigeAb : 1;
    int n = std::max(ab, vergeben.empty() ? 1 : *vergeben.rbegin() + 1);
    while (!startnummerFrei(v, t, n, starterId))
        ++n;
    return n;
}

Meldung &melde(Veranstaltung &v, Turnier &t, int starterId)
{
    if (Meldung *m = meldungVon(t, starterId))
        return *m;
    Meldung m;
    m.starterId = starterId;
    m.startnummer = naechsteStartnummer(v, t, starterId);
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        if (Starter *s = findeStarter(v, starterId); s && s->globaleNummer == 0)
            s->globaleNummer = m.startnummer;
    t.meldungen.push_back(m);
    return t.meldungen.back();
}

bool setzeStartnummer(Veranstaltung &v, Turnier &t, int starterId, int nummer)
{
    if (!startnummerFrei(v, t, nummer, starterId))
        return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier) {
        if (Meldung *m = meldungVon(t, starterId)) {
            ersetzeInRunden(t, m->startnummer, nummer);
            m->startnummer = nummer;
        }
        return true;
    }
    for (Turnier &x : v.turniere) {
        Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        if (m) {
            ersetzeInRunden(x, m->startnummer, nummer);
            m->startnummer = nummer;
        }
    }
    if (Starter *s = findeStarter(v, starterId); s && v.startnummernModus == StartnummernModus::Einheitlich)
        s->globaleNummer = nummer;
    return true;
}

void entferneMeldung(Turnier &t, int starterId)
{
    const auto it = std::find_if(t.meldungen.begin(), t.meldungen.end(),
                                 [&](const Meldung &m) { return m.starterId == starterId; });
    if (it == t.meldungen.end())
        return;
    const int nummer = it->startnummer;
    t.meldungen.erase(it);
    for (Runde &r : t.runden) {
        const auto p = std::find(r.startnummern.begin(), r.startnummern.end(), nummer);
        if (p == r.startnummern.end())
            continue;
        const auto i = p - r.startnummern.begin();
        r.startnummern.erase(p);
        gibPhaseFrei(r); // Starterfeld geändert: neu ableiten (Regel-Engine Schritt 6)
        for (auto &tanz : r.wertungen)
            if (i < static_cast<std::ptrdiff_t>(tanz.size()))
                tanz.erase(tanz.begin() + i);
        if (i < static_cast<std::ptrdiff_t>(r.kreuzsummen.size()))
            r.kreuzsummen.erase(r.kreuzsummen.begin() + i);
        std::erase_if(r.ausfaelle, [&](const Rundenausfall &a) { return a.startnummer == nummer; });
        std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.startnummer == nummer; });
    }
}

bool nummernPassenZu(const Veranstaltung &v, StartnummernModus modus)
{
    std::map<std::pair<std::string, int>, int> nummerVon;               // Tag, Starter → Nummer
    std::map<std::tuple<std::string, StarterArt, int>, int> starterMit; // Tag, Art, Nummer → Starter
    const auto pruefe = [&](const std::string &tag, int starterId, int nummer) {
        if (nummer <= 0)
            return true;
        const Starter *s = findeStarter(v, starterId);
        const auto a = nummerVon.emplace(std::pair(tag, starterId), nummer).first;
        const auto b = starterMit.emplace(std::tuple(tag, s ? s->art : StarterArt::Paar, nummer), starterId).first;
        return a->second == nummer && b->second == starterId;
    };
    if (modus == StartnummernModus::Einheitlich)
        for (const Starter &s : v.starter)
            if (!pruefe({}, s.id, s.globaleNummer))
                return false;
    for (const Turnier &t : v.turniere) {
        std::set<int> imTurnier;
        const std::string tag = modus == StartnummernModus::JeTag ? nummerntag(v, t) : std::string();
        for (const Meldung &m : t.meldungen) {
            if (m.startnummer > 0 && !imTurnier.insert(m.startnummer).second)
                return false;
            if (modus != StartnummernModus::JeTurnier && !pruefe(tag, m.starterId, m.startnummer))
                return false;
        }
    }
    return true;
}

bool einheitlichMoeglich(const Veranstaltung &v) { return nummernPassenZu(v, StartnummernModus::Einheitlich); }

std::string wdsfNummernHinweis(const Veranstaltung &v, const Turnier &t)
{
    std::set<int> falsch;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer > 0 && !imWdsfBereich(m.startnummer) && wdsfMeldung(v, t, m))
            falsch.insert(m.startnummer);
    if (falsch.empty())
        return {};
    std::string liste;
    int n = 0;
    for (int nr : falsch) {
        if (n++ == 8) {
            liste += ", …";
            break;
        }
        liste += (liste.empty() ? "" : ", ") + std::to_string(nr);
    }
    return satz("WDSF-Turnier: Startnummern müssen zwischen %1 und %2 liegen (WDSF Rules D.4.5). Zu ändern: %3.",
                kWdsfStartnummerVon, kWdsfStartnummerBis, liste);
}

Nummernvergabe vergebeStartnummern(Veranstaltung &v)
{
    Nummernvergabe e;
    const bool einheitlich = v.startnummernModus == StartnummernModus::Einheitlich;
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;

    // Turniere gemeinsamer Reichweite, in der Reihenfolge des Programms.
    std::vector<std::pair<std::string, std::vector<int>>> gruppen;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const std::string schluessel = einheitlich ? std::string()
                                       : jeTurnier ? std::to_string(i)
                                                   : nummerntag(v, v.turniere[static_cast<size_t>(i)]);
        const auto g = std::find_if(gruppen.begin(), gruppen.end(), [&](const auto &x) { return x.first == schluessel; });
        if (g == gruppen.end())
            gruppen.push_back({schluessel, {i}});
        else
            g->second.push_back(i);
    }

    std::map<std::pair<int, int>, int> neu; // Turnier, Starter → Nummer
    std::map<int, int> global;
    for (const auto &[schluessel, indizes] : gruppen) {
        struct Teilnahme {
            std::vector<int> turniere;
            bool wdsf = false;
            int fest = 0; // Nummer, die bleibt
        };
        std::map<int, Teilnahme> teilnahmen;
        for (int i : indizes) {
            const Turnier &t = v.turniere[static_cast<size_t>(i)];
            for (const Meldung &m : t.meldungen) {
                Teilnahme &x = teilnahmen[m.starterId];
                x.turniere.push_back(i);
                x.wdsf = x.wdsf || wdsfMeldung(v, t, m);
                if (x.fest == 0 && m.startnummer > 0 && (!t.runden.empty() || m.anwesenheit == Anwesenheit::Anwesend))
                    x.fest = m.startnummer;
            }
        }
        std::map<StarterArt, std::set<int>> belegt;
        std::map<int, std::set<int>> belegtImTurnier;
        const auto trageEin = [&](const Starter &s, const Teilnahme &x, int nummer) {
            belegt[s.art].insert(nummer);
            for (int i : x.turniere) {
                belegtImTurnier[i].insert(nummer);
                neu[{i, s.id}] = nummer;
            }
            if (einheitlich)
                global[s.id] = nummer;
        };
        // Erst alles, was bleibt, damit keine neue Nummer darauf fällt.
        for (const Starter &s : v.starter)
            if (const auto x = teilnahmen.find(s.id); x != teilnahmen.end() && x->second.fest > 0)
                trageEin(s, x->second, x->second.fest);

        std::vector<StarterArt> arten{StarterArt::Paar, StarterArt::Einzel, StarterArt::Team};
        if (jeTurnier)
            arten.resize(1); // ein Kreis für alle
        for (const StarterArt art : arten) {
            Nummernkreisergebnis k;
            k.art = art;
            if (jeTurnier)
                k.turnier = indizes.front();
            else if (!einheitlich)
                k.tag = schluessel;
            std::vector<std::pair<const Starter *, const Teilnahme *>> wdsf, uebrige, alle;
            for (const Starter &s : v.starter) {
                const auto x = teilnahmen.find(s.id);
                if (x == teilnahmen.end() || (!jeTurnier && s.art != art))
                    continue;
                (x->second.wdsf ? wdsf : uebrige).emplace_back(&s, &x->second);
                alle.emplace_back(&s, &x->second);
            }
            if (alle.empty())
                continue;
            const auto vergib = [&](const auto &liste, int ab, int bis) {
                int n = ab, offen = 0;
                for (const auto &[s, x] : liste) {
                    int nummer = x->fest;
                    if (nummer > 0) {
                        ++k.behalten;
                    } else {
                        const auto frei = [&](int z) {
                            return !belegt[s->art].count(z) && std::none_of(x->turniere.begin(), x->turniere.end(), [&](int i) {
                                return belegtImTurnier[i].count(z) > 0;
                            });
                        };
                        while (n <= bis && !frei(n))
                            ++n;
                        if (n > bis) {
                            ++offen;
                            continue;
                        }
                        nummer = n++;
                        trageEin(*s, *x, nummer);
                    }
                    nimmAuf(x->wdsf ? k.wdsf : k.uebrige, nummer);
                }
                return offen;
            };
            if (v.startnummernWdsfZuerst && !jeTurnier && !wdsf.empty()) {
                if (const int offen = vergib(wdsf, kWdsfStartnummerVon, kWdsfStartnummerBis); offen > 0) {
                    e.kreise.clear();
                    e.fehler = satz("%1 Starter tanzen WDSF-Turniere, das sind %2 mehr, als Nummern von %3 bis %4 frei sind.",
                                    static_cast<int>(wdsf.size()), offen, kWdsfStartnummerVon, kWdsfStartnummerBis);
                    return e;
                }
                vergib(uebrige, std::max(1, v.startnummernUebrigeAb), kStartnummerMax);
            } else {
                vergib(alle, wdsf.empty() ? 1 : kWdsfStartnummerVon, kStartnummerMax);
            }
            e.kreise.push_back(k);
        }
    }

    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i)
        for (Meldung &m : v.turniere[static_cast<size_t>(i)].meldungen)
            if (const auto n = neu.find({i, m.starterId}); n != neu.end())
                m.startnummer = n->second;
    // Nicht gemeldete Starter bekommen ihre Nummer erst mit der Meldung.
    for (Starter &s : v.starter) {
        const auto n = global.find(s.id);
        s.globaleNummer = n == global.end() ? 0 : n->second;
    }
    return e;
}

} // namespace tz

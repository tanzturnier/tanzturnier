#include "kern/equality.h"
#include "kern/satz.h"

#include "kern/aufstieg.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

namespace {

std::string verbinde(const std::vector<std::string> &l, const std::string &trenner)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : trenner) + x;
    return s;
}

std::string klein(const std::string &s)
{
    std::string n;
    for (char c : s) {
        if (c == '.' || c == ' ' || c == '-' || c == '_')
            continue;
        n += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return n;
}

bool enthaelt(const std::vector<std::string> &l, const std::string &x)
{
    return std::find(l.begin(), l.end(), x) != l.end();
}

// "2027-12-31" → "31.12.2027"; sonst unverändert.
std::string deutschesDatum(const std::string &iso)
{
    if (iso.size() < 10 || iso[4] != '-' || iso[7] != '-')
        return iso;
    return iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4);
}

std::string turnierdatum(const Veranstaltung &v, const Turnier &t)
{
    if (t.datum.size() >= 10)
        return t.datum.substr(0, 10);
    return v.datumVon.size() >= 10 ? v.datumVon.substr(0, 10) : std::string();
}

const Wettbewerbsart *artDesTurniers(const Regelwerk &rw, const Turnier &t)
{
    return rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart);
}

// Startgruppe des Modells ("Hgr.", "Sen. II", "Senioren Gold Cup") → Name wie in
// der Regeldatei; "" wenn nicht zuzuordnen (dann nicht prüfbar, nie unzulässig).
std::string gruppeInDatei(const std::string &g, const Regelwerk &rw, const Turnier &t)
{
    if (g.empty())
        return {};
    std::vector<std::string> bekannt;
    if (const Wettbewerbsart *w = artDesTurniers(rw, t))
        bekannt = w->startgruppen;
    const Equalityregeln &e = rw.regeln.equality;
    for (const auto *l : {&e.startgruppen, &e.serien, &e.altersfolge})
        for (const std::string &x : *l)
            if (!enthaelt(bekannt, x))
                bekannt.push_back(x);
    if (enthaelt(bekannt, g))
        return g;
    const std::string n = klein(g);
    for (const std::string &x : bekannt)
        if (klein(x) == n)
            return x;
    if (const std::string a = aufstiegsStartgruppe(g); !a.empty() && enthaelt(bekannt, a))
        return a;
    // Senioren-Turnierserien: „Gold Cup“, „Sen. Gold“, „Diamond Cup“, „Diamant“
    for (const char *serie : {"gold", "diamond", "diamant"}) {
        if (n.find(serie) == std::string::npos)
            continue;
        const std::string ziel = std::string(serie) == "diamant" ? "diamond" : serie;
        for (const std::string &x : bekannt)
            if (klein(x).find(ziel) != std::string::npos)
                return x;
    }
    return {};
}

std::string fundstelle(const Regelwerk &rw, const std::string &schluessel)
{
    const Equalityregeln &e = rw.regeln.equality;
    std::string f = e.fundstelle(schluessel);
    if (f.empty())
        f = e.fundstelle("pilot");
    if (f.empty())
        f = "Anhang 8";
    const std::string p = rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix;
    return satz("(%1 %2, Pilot DVET)", p, f);
}

std::string formname(const Regelwerk &rw, const Turnier &t, const std::string &kuerzel)
{
    if (const Wettbewerbsart *w = artDesTurniers(rw, t))
        if (const Turnierform *f = w->turnierform(kuerzel))
            return f->name;
    return kuerzel;
}

void pruefeTurnierform(const Turnier &t, const Regelwerk &rw, const std::string &gruppe, std::vector<std::string> &nein,
                       std::vector<std::string> &luecken)
{
    const Equalityregeln &e = rw.regeln.equality;
    const bool serie = !gruppe.empty() && enthaelt(e.serien, gruppe);
    if (t.turnierform.empty()) {
        if (!serie)
            luecken.push_back(satz("Turnierform fehlt: Startberechtigung von Hand prüfen %1", fundstelle(rw, "turnierformen")));
    } else if (!enthaelt(e.turnierformen, t.turnierform) && !serie && !enthaelt(e.ausgeschlosseneFormen, t.turnierform)) {
        std::vector<std::string> namen;
        for (const std::string &k : e.turnierformen)
            namen.push_back(formname(rw, t, k));
        nein.push_back(
            satz("in der Turnierform „%1“ nicht startberechtigt – zulässig: %2 %3", formname(rw, t, t.turnierform),
                 e.serien.empty() ? verbinde(namen, ", ") : satz("%1 und die Senioren-Turnierserien", verbinde(namen, ", ")),
                 fundstelle(rw, serie ? "serien" : "turnierformen")));
    }
}

// Gründe gegen die Zulassung; `luecken` = Teile, die nicht prüfbar sind.
void pruefeTurnier(const Veranstaltung &v, const Turnier &t, const Regelwerk &rw, std::vector<std::string> &nein,
                   std::vector<std::string> &luecken, std::string &gruppe)
{
    const Equalityregeln &e = rw.regeln.equality;
    const std::string datum = turnierdatum(v, t);
    if (!datum.empty() && ((!e.gueltigAb.empty() && datum < e.gueltigAb) || (!e.gueltigBis.empty() && datum > e.gueltigBis)))
        nein.push_back(satz("Turnierdatum %1 außerhalb des Pilotzeitraums %2–%3 %4", deutschesDatum(datum),
                            (e.gueltigAb.empty() ? std::string("…") : deutschesDatum(e.gueltigAb)),
                            (e.gueltigBis.empty() ? std::string("…") : deutschesDatum(e.gueltigBis)), fundstelle(rw, "pilot")));
    gruppe = gruppeInDatei(t.startgruppe, rw, t);
    if (!t.turnierform.empty() && enthaelt(e.ausgeschlosseneFormen, t.turnierform))
        nein.push_back(satz("in der Turnierform „%1“ nicht startberechtigt %2", formname(rw, t, t.turnierform),
                            fundstelle(rw, "ausgeschlossen")));
    if (t.startgruppe.empty())
        luecken.push_back(
            satz("Startgruppe des Turniers fehlt: Startberechtigung von Hand prüfen %1", fundstelle(rw, "startgruppen")));
    else if (gruppe.empty())
        luecken.push_back(satz("Startgruppe „%1“ nicht zuzuordnen: Startberechtigung von Hand prüfen %2", t.startgruppe,
                               fundstelle(rw, "startgruppen")));
    else if (!enthaelt(e.startgruppen, gruppe))
        nein.push_back(satz("in der Startgruppe „%1“ nicht startberechtigt – zulässig: %2 %3", gruppe,
                            verbinde(e.startgruppen, ", "), fundstelle(rw, "startgruppen")));
    pruefeTurnierform(t, rw, gruppe, nein, luecken);
}

// Altersgruppe laut Startbuch gegen die Startgruppe des Turniers: ab
// `naechstjuengereAb` auch die nächstjüngere Altersgruppe, sonst nur die eigene.
// Ohne Startbuch-Gruppe keine Prüfung.
std::string altersgruppenHinweis(const Regelwerk &rw, const Turnier &t, const Starter &s)
{
    const Equalityregeln &e = rw.regeln.equality;
    if (!e.vorhanden || e.altersfolge.empty())
        return {};
    const std::string ziel = gruppeInDatei(t.startgruppe, rw, t);
    const auto zi = std::find(e.altersfolge.begin(), e.altersfolge.end(), ziel);
    if (ziel.empty() || zi == e.altersfolge.end())
        return {}; // Serie oder unbekannt: keine Altersgruppen-Prüfung
    const std::string art = aufstiegsTurnierart(t.turnierart);
    for (const Startbuchstand &b : s.startbuch) {
        if (b.startgruppe.empty() || (!art.empty() && aufstiegsTurnierart(b.turnierart) != art))
            continue;
        const std::string eigen = gruppeInDatei(b.startgruppe, rw, t);
        const auto ei = std::find(e.altersfolge.begin(), e.altersfolge.end(), eigen);
        if (eigen.empty() || ei == e.altersfolge.end() || ei == zi || ei < zi)
            return {}; // eigene Gruppe oder älter (Turnier älter als Paar: allgemeine TSO, hier nicht geprüft)
        const auto ab = std::find(e.altersfolge.begin(), e.altersfolge.end(), e.naechstjuengereAb);
        if (ei - zi == 1 && ab != e.altersfolge.end() && ei >= ab)
            return {}; // nächstjüngere Altersgruppe zulässig
        return satz("Altersgruppe laut Startbuch „%1“: in der Startgruppe „%2“ nicht startberechtigt – %3 %4", eigen, ziel,
                    (e.naechstjuengereAb.empty() ? satz("nur die eigene Altersgruppe")
                                                 : satz("ab %1 nur zusätzlich die nächstjüngere", e.naechstjuengereAb)),
                    fundstelle(rw, "naechstjuengere"));
    }
    return {};
}

std::string nr(int startnummer)
{
    return startnummer > 0 ? satz(" Nr. %1", startnummer) : std::string();
}

std::vector<std::string> sammelnr(const std::vector<int> &l)
{
    std::vector<std::string> s;
    for (int n : l)
        s.push_back(std::to_string(n));
    return s;
}

} // namespace

std::string Equalitystatus::zeile() const
{
    const std::string w = zulassung == Equalityzulassung::Ja     ? "ja"
                    : zulassung == Equalityzulassung::Nein ? "nein"
                                                           : satz("nicht prüfbar");
    std::string s = satz("Equality-Paare zugelassen: %1", w);
    if (!gruende.empty())
        s += zulassung == Equalityzulassung::Ja ? " (" + verbinde(gruende, "; ") + ")" : " – " + verbinde(gruende, "; ");
    return s;
}

Equalitystatus equalityImTurnier(const Veranstaltung &v, const Turnier &t)
{
    Equalitystatus st;
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const Equalityregeln &e = rw.regeln.equality;
    if (rw.fehlt) {
        st.gruende.push_back(satz("Regelwerk des Turniers nicht geladen: keine Equality-Prüfung möglich"));
        return st;
    }
    if (!e.vorhanden) {
        st.gruende.push_back(satz("das Regelwerk %1 enthält keine Equality-Regeln: keine Equality-Prüfung möglich (Pilot DVET "
                                  "nach TSO 2027 Anhang 8 von Hand prüfen)",
                                  regelwerkAnzeige(rw)));
        return st;
    }
    if (!t.wettbewerbsart.empty() && t.wettbewerbsart != "Einzel") {
        st.gruende.push_back(satz("der Equality-Pilot regelt nur Einzelturniere Paartanz %1", fundstelle(rw, "pilot")));
        return st;
    }
    std::vector<std::string> nein, luecken;
    std::string gruppe;
    pruefeTurnier(v, t, rw, nein, luecken, gruppe);
    if (!nein.empty()) {
        st.zulassung = Equalityzulassung::Nein;
        st.gruende = nein;
        return st;
    }
    if (!luecken.empty()) {
        st.gruende = luecken;
        return st;
    }
    st.zulassung = Equalityzulassung::Ja;
    const bool serie = enthaelt(e.serien, gruppe);
    st.gruende.push_back((t.turnierform.empty() ? std::string() : formname(rw, t, t.turnierform) + ", ") + gruppe
                         + (serie && !enthaelt(e.turnierformen, t.turnierform) ? satz(" (Senioren-Turnierserie)") : "") + " "
                         + fundstelle(rw, serie ? "serien" : "turnierformen"));
    return st;
}

std::string mindestalterHinweis(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const Equalityregeln &e = rw.regeln.equality;
    if (!e.vorhanden || e.mindestalter <= 0)
        return {};
    const std::string d = turnierdatum(v, t);
    return satz("Mindestalter %1 Jahre beider Personen am %2 bestätigen %3", e.mindestalter,
                (d.size() >= 4 ? "31.12." + d.substr(0, 4) : satz("31.12. des Wettkampfjahres")), fundstelle(rw, "mindestalter"));
}

std::vector<std::string> zulassungshinweise(const Veranstaltung &v, const Turnier &t, const Starter &s, int startnummer,
                                            bool mitAlter)
{
    std::vector<std::string> h;
    if (!istEquality(s) || istBreitensportwettbewerb(t)) // Zulassung regelt die Ausschreibung, nicht die TSO
        return h;
    const std::string wer = satz("Equality-Paar%1: ", nr(startnummer));
    const Equalitystatus st = equalityImTurnier(v, t);
    if (st.zulassung != Equalityzulassung::Ja)
        for (const std::string &g : st.gruende)
            h.push_back(wer + g);
    if (st.zulassung != Equalityzulassung::Nein)
        if (const std::string a = altersgruppenHinweis(regelnDesTurniers(v, t), t, s); !a.empty())
            h.push_back(wer + a);
    if (mitAlter)
        if (const std::string m = mindestalterHinweis(v, t); !m.empty())
            h.push_back(wer + m);
    return h;
}

std::vector<std::string> zulassungshinweiseImTurnier(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::string> h;
    if (istBreitensportwettbewerb(t))
        return h;
    std::vector<int> paare;
    std::vector<std::pair<int, const Starter *>> liste;
    for (const Meldung &m : t.meldungen)
        if (startet(m))
            if (const Starter *s = findeStarter(v, m.starterId); s && istEquality(*s)) {
                paare.push_back(m.startnummer);
                liste.emplace_back(m.startnummer, s);
            }
    if (paare.empty())
        return h;
    std::sort(paare.begin(), paare.end());
    std::sort(liste.begin(), liste.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    const std::string wer = (paare.size() == 1 ? satz("Equality-Paar Nr. ") : satz("Equality-Paare Nr. "))
                            + verbinde(sammelnr(paare), ", ") + ": ";
    const Equalitystatus st = equalityImTurnier(v, t);
    if (st.zulassung != Equalityzulassung::Ja)
        for (const std::string &g : st.gruende)
            h.push_back(wer + g);
    if (st.zulassung != Equalityzulassung::Nein)
        for (const auto &[n, s] : liste)
            if (const std::string a = altersgruppenHinweis(regelnDesTurniers(v, t), t, *s); !a.empty())
                h.push_back(satz("Equality-Paar Nr. %1: %2", n, a));
    if (const std::string m = mindestalterHinweis(v, t); !m.empty())
        h.push_back(wer + m);
    return h;
}

std::vector<std::string> zulassungshinweiseImBereich(const Veranstaltung &v, const Checkinbereich &b, int starterId)
{
    std::vector<std::string> h;
    const Starter *s = findeStarter(v, starterId);
    if (!s || !istEquality(*s))
        return h;
    const std::vector<int> turniere = turniereImBereich(v, b);
    for (int i : turniere) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungVon(t, starterId);
        if (!m || m->status == Meldestatus::Abgemeldet)
            continue;
        const std::string titel = t.titel.empty() ? artzusatz(t, " ") + t.startgruppe + " " + t.startklasse + " " + artImNamen(t) : t.titel;
        for (const std::string &x : zulassungshinweise(v, t, *s, m->startnummer, turniere.size() == 1))
            h.push_back(turniere.size() == 1 ? x : titel + " – " + x);
    }
    if (turniere.size() > 1) // Mindestalter einmal für alle Turniere des Bereichs
        for (int i : turniere)
            if (meldungVon(v.turniere[static_cast<std::size_t>(i)], starterId))
                if (const std::string a = mindestalterHinweis(v, v.turniere[static_cast<std::size_t>(i)]); !a.empty()) {
                    h.push_back(satz("Equality-Paar: %1", a));
                    break;
                }
    return h;
}

std::vector<int> startnummernOhneAufstieg(const Veranstaltung &v, const Turnier &t)
{
    std::vector<int> l;
    // Auch ohne Regeldaten: ein Equality-Paar bekommt nie Aufstiegsdaten (im
    // Zweifel gesperrt; der Pilot schließt sie ausdrücklich aus).
    const Equalityregeln &e = regelnDesTurniers(v, t).regeln.equality;
    if (e.vorhanden && e.aufstiegswertung)
        return l;
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = findeStarter(v, m.starterId); s && istEquality(*s) && m.startnummer > 0)
            l.push_back(m.startnummer);
    std::sort(l.begin(), l.end());
    return l;
}

bool ohneAufstieg(const Veranstaltung &v, const Turnier &t, int startnummer)
{
    const auto l = startnummernOhneAufstieg(v, t);
    return std::binary_search(l.begin(), l.end(), startnummer);
}

bool equalityImTurnierGemeldet(const Veranstaltung &v, const Turnier &t)
{
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = findeStarter(v, m.starterId); s && istEquality(*s))
            return true;
    return false;
}

std::string equalityFundstelle(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const std::string p = rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix;
    const std::string f = rw.regeln.equality.fundstelle("pilot");
    // Ohne Regeldaten (z. B. TSO 2026): der Pilot steht in TSO 2027 Anhang 8.
    return rw.regeln.equality.vorhanden && !f.empty() ? p + " " + f : std::string("TSO Anhang 8");
}

} // namespace tz

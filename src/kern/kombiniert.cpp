#include "kern/kombiniert.h"
#include "kern/begriffe.h"

#include "kern/auswertung.h"
#include "kern/doppelstart.h"
#include "kern/regelfassung.h"
#include "kern/regelwerk.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <set>

namespace tz {

namespace {

const Turnier *turnierMitId(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}
Turnier *turnierMitId(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

std::string praefix(const Regelwerk &rw)
{
    return rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix;
}

// Fundstelle aus dem Kombinationsblock mit Präfix; Rückfall auf "kombiniert".
std::string fs(const Regelwerk &rw, const std::string &schluessel, const std::string &rueckfall = "F I 6.1")
{
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    std::string f = k.fundstelle(schluessel);
    if (f.empty())
        f = k.fundstelle("kombiniert");
    return praefix(rw) + " " + (f.empty() ? rueckfall : f);
}

std::vector<std::string> bekannteGruppen(const Regelwerk &rw, const Turnier &t)
{
    std::vector<std::string> b = rw.regeln.kombiniert.gruppenfolge;
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart))
        for (const std::string &g : w->startgruppen)
            if (std::find(b.begin(), b.end(), g) == b.end())
                b.push_back(g);
    return b;
}

std::string gruppeImRegelwerk(const Regelwerk &rw, const Turnier &t)
{
    return startgruppeImRegelwerk(t.startgruppe, bekannteGruppen(rw, t));
}

int indexIn(const std::vector<std::string> &l, const std::string &x)
{
    const auto it = std::find(l.begin(), l.end(), x);
    return it == l.end() ? -1 : static_cast<int>(it - l.begin());
}

// Rang der Startklasse (E < D < … < S) aus der Wettbewerbsart; -1 unbekannt.
int klassenrang(const Regelwerk &rw, const Turnier &t, const std::string &klasse)
{
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart))
        return indexIn(w->startklassen, klasse);
    return -1;
}

std::string bezeichnung(const Turnier &t)
{
    std::string s = t.startgruppe;
    if (!t.startklasse.empty())
        s += (s.empty() ? "" : " ") + t.startklasse;
    if (!t.turnierart.empty())
        s += (s.empty() ? "" : " ") + t.turnierart;
    return s.empty() ? t.titel : s;
}

// Name in Texten: Titel, sonst Startgruppe/Startklasse/Turnierart.
std::string name(const Turnier &t) { return t.titel.empty() ? bezeichnung(t) : t.titel; }

std::string verbinde(const std::vector<std::string> &l, const std::string &trenner)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : trenner) + x;
    return s;
}

// Behält Ursprungsturnier `o` gegenüber `x` die Plätze laut Gesamtergebnis
// (F I 7.1.10)? `fs`: Fundstelle (ohne Präfix) der angewandten Regel.
bool behaeltGesamt(const Regelwerk &rw, const Turnier &o, const Turnier &x, std::string *fundstelle)
{
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const std::string go = gruppeImRegelwerk(rw, o), gx = gruppeImRegelwerk(rw, x);
    const Kombinationsbereich *b = k.vorhanden ? k.bereich(go) : nullptr;
    auto setze = [&](bool gesamt) {
        if (fundstelle)
            *fundstelle = b ? b->fundstelle + (gesamt ? ".1" : ".2") : k.fundstelle("ergebnis");
        return gesamt;
    };
    if (!k.vorhanden)
        return setze(false);
    if (go == gx && !go.empty() && o.startklasse != x.startklasse) {
        const int ro = klassenrang(rw, o, o.startklasse), rx = klassenrang(rw, x, x.startklasse);
        if (ro < 0 || rx < 0)
            return setze(false);
        return setze((ro > rx) == k.hoehereKlasseBehaeltGesamt);
    }
    if (go != gx && o.startklasse == x.startklasse && b) {
        const int io = indexIn(k.gruppenfolge, go), ix = indexIn(k.gruppenfolge, gx);
        if (io < 0 || ix < 0)
            return setze(false);
        return setze((io > ix) == b->aeltereBehaeltGesamt);
    }
    return setze(false);
}

} // namespace

const Turnier *fuehrendesTurnier(const Veranstaltung &v, const Turnier &t)
{
    for (const Turnier &f : v.turniere)
        if (f.id != t.id
            && std::find(f.kombination.mitTurnierIds.begin(), f.kombination.mitTurnierIds.end(), t.id)
                   != f.kombination.mitTurnierIds.end())
            return &f;
    return nullptr;
}

std::vector<const Turnier *> partnerturniere(const Veranstaltung &v, const Turnier &fuehrend)
{
    std::vector<const Turnier *> l;
    for (int id : fuehrend.kombination.mitTurnierIds)
        if (const Turnier *p = turnierMitId(v, id); p && p->id != fuehrend.id)
            l.push_back(p);
    return l;
}

bool istKombiniert(const Veranstaltung &v, const Turnier &t)
{
    return t.kombination.gesetzt() || fuehrendesTurnier(v, t);
}

Kombinationspruefung pruefeKombination(const Veranstaltung &v, const Turnier &a, const Turnier &b)
{
    Kombinationspruefung p;
    const Regelwerk &rw = regelnDesTurniers(v, a);
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const std::string kopf = "Kombination " + bezeichnung(a) + " / " + bezeichnung(b) + ": ";
    auto urteil = [&](Kombinationsurteil u, std::string grund) {
        p.urteil = u;
        if (!grund.empty())
            p.gruende.push_back(std::move(grund));
    };
    if (a.wettbewerbsart != b.wettbewerbsart || a.turnierart != b.turnierart)
        p.zusatz.push_back("Wettbewerbsart oder Turnierart verschieden (" + bezeichnung(a) + " / " + bezeichnung(b)
                           + ") – kombiniert werden nur Turniere derselben Turnierart.");
    if (a.taenze != b.taenze)
        p.zusatz.push_back("Tänze verschieden – getanzt werden die des führenden Turniers (" + verbinde(a.taenze, ", ") + ").");
    if (a.turnierform != b.turnierform)
        p.zusatz.push_back("Turnierform verschieden (" + a.turnierform + " / " + b.turnierform
                           + ") – es gilt die des führenden Turniers.");
    if (!k.vorhanden) {
        urteil(Kombinationsurteil::NichtPruefbar,
               "Regelwerk " + rw.anzeigename + " enthält keine Regeln für kombinierte Turniere – Zulässigkeit nicht prüfbar.");
        p.zeile = kopf + "nicht prüfbar (" + p.gruende.back() + ")";
        return p;
    }
    if (a.wettbewerbsart != b.wettbewerbsart || a.turnierart != b.turnierart)
        urteil(Kombinationsurteil::Unzulaessig, "");
    const std::string ga = gruppeImRegelwerk(rw, a), gb = gruppeImRegelwerk(rw, b);
    const bool gleicheGruppe = !ga.empty() ? ga == gb : a.startgruppe == b.startgruppe;
    const bool gleicheKlasse = a.startklasse == b.startklasse;
    if (gleicheGruppe && gleicheKlasse) {
        urteil(Kombinationsurteil::Unzulaessig, "gleiche Startgruppe und Startklasse – das ist kein kombiniertes Turnier ("
                                                    + fs(rw, "kombiniert") + ")");
    } else if (!gleicheGruppe && !gleicheKlasse) {
        urteil(Kombinationsurteil::Unzulaessig,
               "Startgruppe und Startklasse verschieden – kombiniert werden Startgruppen derselben Startklasse ("
                   + fs(rw, "startgruppen") + ") oder Startklassen derselben Startgruppe (" + fs(rw, "startklassen") + ")");
    } else if (!gleicheGruppe) {
        p.art = "Startgruppen";
        const int ia = indexIn(k.gruppenfolge, ga), ib = indexIn(k.gruppenfolge, gb);
        if (ia < 0 || ib < 0) {
            urteil(Kombinationsurteil::NichtPruefbar, "Startgruppe „" + (ia < 0 ? a.startgruppe : b.startgruppe)
                                                          + "“ nicht in der Reihe der Startgruppen – Zulässigkeit nicht prüfbar ("
                                                          + fs(rw, "startgruppen") + ")");
        } else {
            const int abstand = std::abs(ia - ib);
            if (p.urteil != Kombinationsurteil::Unzulaessig) {
                if (abstand == 1)
                    urteil(Kombinationsurteil::Zulaessig, startgruppeKurz(ga) + " und " + startgruppeKurz(gb)
                                                              + " aufeinanderfolgend, gleiche Startklasse ("
                                                              + fs(rw, "startgruppen") + ")");
                else if (abstand == 2 && k.ueberEineGruppeMitAusnahme)
                    urteil(Kombinationsurteil::MitAusnahme,
                           "über eine Startgruppe hinweg nur in Ausnahmefällen mit Genehmigung (" + fs(rw, "startgruppen") + ")");
                else
                    urteil(Kombinationsurteil::Unzulaessig,
                           "Startgruppen nicht aufeinanderfolgend (" + fs(rw, "startgruppen") + ")");
            }
            const Kombinationsbereich *ba = k.bereich(ga), *bb = k.bereich(gb);
            if (ba && bb && ba != bb)
                p.zusatz.push_back("Startgruppen aus verschiedenen Altersbereichen (" + ba->name + " / " + bb->name
                                   + "): beide Teillisten werden nach der Platzierung in der eigenen Startgruppe "
                                     "neu durchnummeriert ("
                                   + praefix(rw) + " " + ba->fundstelle + ".2 / " + bb->fundstelle + ".2; Annahme AP1.22).");
        }
    } else {
        p.art = "Startklassen";
        bool gefunden = false;
        for (const auto &[n, h] : k.klassenpaare)
            gefunden = gefunden || (n == a.startklasse && h == b.startklasse) || (n == b.startklasse && h == a.startklasse);
        if (p.urteil != Kombinationsurteil::Unzulaessig) {
            std::vector<std::string> paare;
            for (const auto &[n, h] : k.klassenpaare)
                paare.push_back(n + "/" + h);
            urteil(gefunden ? Kombinationsurteil::Zulaessig : Kombinationsurteil::Unzulaessig,
                   gefunden ? "Startklassen " + a.startklasse + " und " + b.startklasse
                                  + " aufeinanderfolgend mit gleicher Tanzzahl (" + fs(rw, "startklassen") + ")"
                            : "Startklassen " + a.startklasse + " und " + b.startklasse
                                  + " nicht kombinierbar, zulässig nur " + verbinde(paare, ", ") + " ("
                                  + fs(rw, "startklassen") + ")");
        }
    }
    const char *wort = p.urteil == Kombinationsurteil::Zulaessig     ? "zulässig"
                       : p.urteil == Kombinationsurteil::MitAusnahme ? "nur mit Ausnahmegenehmigung"
                       : p.urteil == Kombinationsurteil::Unzulaessig ? "nicht zulässig"
                                                                      : "nicht prüfbar";
    p.zeile = kopf + wort + (p.gruende.empty() ? std::string() : " (" + verbinde(p.gruende, "; ") + ")");
    return p;
}

int offeneMeldungenImPartner(const Veranstaltung &v, const Turnier &fuehrend)
{
    int n = 0;
    for (const Turnier *p : partnerturniere(v, fuehrend))
        n += static_cast<int>(p->meldungen.size());
    return n;
}

std::vector<std::string> kombinationshinweise(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::string> h;
    if (const Turnier *f = fuehrendesTurnier(v, t)) {
        const Regelwerk &rw = regelnDesTurniers(v, *f);
        h.push_back("Kombiniert mit „" + name(*f) + "“: gemeinsam getanzt wird dort, die Plätze dieses Turniers ergeben sich aus "
                    "dem Teilergebnis (" + fs(rw, "ergebnis", "F I 7.1.10") + ").");
        if (!t.meldungen.empty())
            h.push_back(std::to_string(t.meldungen.size()) + (t.meldungen.size() == 1 ? " Meldung steht" : " Meldungen stehen")
                        + " noch hier und nicht im führenden Turnier – dort im Kasten „Kombiniertes Turnier“ übernehmen.");
        return h;
    }
    if (!t.kombination.gesetzt())
        return h;
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const auto partner = partnerturniere(v, t);
    for (int id : t.kombination.mitTurnierIds)
        if (!turnierMitId(v, id) || id == t.id)
            h.push_back("Kombination: Partnerturnier " + std::to_string(id) + " fehlt in der Veranstaltung.");
    const int hoechstens = k.vorhanden ? k.hoechstens : 2;
    if (static_cast<int>(partner.size()) + 1 > hoechstens)
        h.push_back("Kombination: " + std::to_string(partner.size() + 1) + " Turniere – kombiniert werden immer nur "
                    + std::to_string(hoechstens) + " (" + fs(rw, "hoechstens") + ").");
    for (const Turnier *p : partner) {
        const Kombinationspruefung pr = pruefeKombination(v, t, *p);
        h.push_back(pr.zeile + ".");
        for (const std::string &z : pr.zusatz)
            h.push_back(z);
    }
    if (t.kombination.genehmigtVon.empty())
        h.push_back("Kombination: nicht vermerkt, wer genehmigt hat – Entscheidung vor Turnierbeginn (" + fs(rw, "entscheidung")
                    + "), Vermerk im Turnierbericht mit Namen (" + fs(rw, "genehmigung") + ").");
    if (const int n = offeneMeldungenImPartner(v, t))
        h.push_back("Kombination: " + std::to_string(n) + (n == 1 ? " Meldung steht" : " Meldungen stehen")
                    + " noch im Partnerturnier – im Kasten „Kombiniertes Turnier“ übernehmen.");
    std::set<int> erlaubt(t.kombination.mitTurnierIds.begin(), t.kombination.mitTurnierIds.end());
    for (const Meldung &m : t.meldungen)
        if (m.ursprungTurnierId != 0 && !erlaubt.count(m.ursprungTurnierId))
            h.push_back("Nr. " + std::to_string(m.startnummer) + ": Ursprungsturnier " + std::to_string(m.ursprungTurnierId)
                        + " gehört nicht zur Kombination.");
    // F I 7.1.10: maßgeblich ist die eigene Startgruppe, nie die Doppelstartgruppe.
    for (const Meldung &m : t.meldungen) {
        const Turnier *u = ursprungDerMeldung(t, m) == t.id ? &t : turnierMitId(v, m.ursprungTurnierId);
        const Starter *s = findeStarter(v, m.starterId);
        if (!u || !s)
            continue;
        const Doppelstartbefund d = pruefeDoppelstart(v, *u, *s);
        if (d.doppelstart() && !d.eigeneGruppe.empty())
            h.push_back("Nr. " + std::to_string(m.startnummer) + ": Doppelstart (eigene Startgruppe " + d.eigeneGruppe
                        + ") – im kombinierten Turnier gilt die eigene Startgruppe, nie die Doppelstartgruppe ("
                        + fs(rw, "ergebnis", "F I 7.1.10") + "); Teilliste „" + name(*u)
                        + "“ mit der Turnierleitung prüfen (Annahme AP1.24).");
    }
    return h;
}

std::string kombinationshindernis(const Veranstaltung &v, const Turnier &fuehrend)
{
    if (!fuehrend.kombination.gesetzt())
        return {};
    const Regelwerk &rw = regelnDesTurniers(v, fuehrend);
    if (rw.regeln.kombiniert.genehmigungPflicht && fuehrend.kombination.genehmigtVon.empty())
        return "Kombiniertes Turnier: vermerken, wer genehmigt hat (" + fs(rw, "genehmigung")
               + "; Entscheidung vor Turnierbeginn, " + fs(rw, "entscheidung") + ") – im Kasten „Kombiniertes Turnier“ eintragen.";
    if (const int n = offeneMeldungenImPartner(v, fuehrend))
        return "Kombiniertes Turnier: " + std::to_string(n) + (n == 1 ? " Meldung steht" : " Meldungen stehen")
               + " noch im Partnerturnier – im Kasten „Kombiniertes Turnier“ übernehmen.";
    return {};
}

std::string kombiniere(Veranstaltung &v, int fuehrendId, int partnerId, const std::string &genehmigtVon,
                       const std::string &genehmigtAm)
{
    Turnier *f = turnierMitId(v, fuehrendId);
    Turnier *p = turnierMitId(v, partnerId);
    if (!f || !p)
        return "Turnier nicht gefunden.";
    if (f == p)
        return "Ein Turnier lässt sich nicht mit sich selbst kombinieren.";
    if (fuehrendesTurnier(v, *f))
        return "„" + name(*f) + "“ ist selbst schon in einem anderen Turnier kombiniert.";
    if (p->kombination.gesetzt())
        return "„" + name(*p) + "“ führt selbst eine Kombination.";
    if (const Turnier *x = fuehrendesTurnier(v, *p); x && x != f)
        return "„" + name(*p) + "“ ist schon mit „" + name(*x) + "“ kombiniert.";
    if (f->wettbewerbsart != p->wettbewerbsart)
        return "Verschiedene Wettbewerbsarten lassen sich nicht gemeinsam tanzen.";
    if (!p->runden.empty())
        return "„" + name(*p) + "“ hat schon Runden – kombinieren nur vor dem Start.";
    const bool neu = std::find(f->kombination.mitTurnierIds.begin(), f->kombination.mitTurnierIds.end(), partnerId)
                     == f->kombination.mitTurnierIds.end();
    if (!f->runden.empty() && neu)
        return "„" + name(*f) + "“ hat schon Runden – kombinieren nur vor dem Start.";
    if (!f->runden.empty() && !p->meldungen.empty())
        return "„" + name(*f) + "“ hat schon Runden – neue Meldungen lassen sich nicht mehr übernehmen.";
    std::vector<std::string> doppelt;
    for (const Meldung &m : p->meldungen) {
        for (const Meldung &o : f->meldungen) {
            if (o.starterId == m.starterId)
                doppelt.push_back("Starter von Nr. " + std::to_string(m.startnummer) + " in beiden Turnieren gemeldet");
            else if (o.startnummer == m.startnummer && m.startnummer > 0)
                doppelt.push_back("Startnummer " + std::to_string(m.startnummer) + " in beiden Turnieren vergeben");
        }
    }
    if (!doppelt.empty())
        return "Kombinieren nicht möglich: " + verbinde(doppelt, "; ") + ". Bitte vorher umnummerieren bzw. eine Meldung streichen.";
    if (neu)
        f->kombination.mitTurnierIds.push_back(partnerId);
    f->kombination.genehmigtVon = genehmigtVon;
    f->kombination.genehmigtAm = genehmigtAm;
    for (Meldung &m : p->meldungen) {
        m.ursprungTurnierId = partnerId;
        f->meldungen.push_back(m);
    }
    p->meldungen.clear();
    return {};
}

std::string loeseKombination(Veranstaltung &v, int fuehrendId)
{
    Turnier *f = turnierMitId(v, fuehrendId);
    if (!f || !f->kombination.gesetzt())
        return "Das Turnier ist nicht kombiniert.";
    if (!f->runden.empty())
        return "„" + name(*f) + "“ hat schon Runden – die Kombination lässt sich nicht mehr lösen.";
    std::vector<Meldung> bleiben;
    for (Meldung &m : f->meldungen) {
        Turnier *u = m.ursprungTurnierId != 0 ? turnierMitId(v, m.ursprungTurnierId) : nullptr;
        if (u && u != f) {
            Meldung zurueck = m;
            zurueck.ursprungTurnierId = 0;
            u->meldungen.push_back(zurueck);
        } else {
            m.ursprungTurnierId = 0; // Ursprung fehlt: bleibt im führenden Turnier
            bleiben.push_back(m);
        }
    }
    f->meldungen = std::move(bleiben);
    f->kombination = {};
    return {};
}

std::vector<Teilzeile> teilzeilen(const Gesamtergebnis &g, const std::vector<int> &nummern, bool lautGesamt)
{
    std::vector<Teilzeile> z;
    for (const Ergebniszeile &e : g.zeilen)
        if (std::find(nummern.begin(), nummern.end(), e.startnummer) != nummern.end())
            z.push_back({e.startnummer, e.platz, e.platz});
    if (lautGesamt)
        return z;
    // Neu durchnummerieren: wer im Gesamtergebnis denselben Platzbereich hat,
    // teilt sich auch hier den Platz (nur unter den Paaren dieses Turniers).
    int platziert = 0;
    for (std::size_t i = 0; i < z.size();) {
        if (z[i].gesamt.ohnePlatz()) {
            z[i].turnier = {};
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        while (j < z.size() && z[j].gesamt == z[i].gesamt)
            ++j;
        const int von = platziert + 1, bis = platziert + static_cast<int>(j - i);
        for (std::size_t x = i; x < j; ++x)
            z[x].turnier = {von, bis};
        platziert = bis;
        i = j;
    }
    return z;
}

std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend, const Gesamtergebnis &g)
{
    std::vector<Teilergebnis> l;
    if (!fuehrend.kombination.gesetzt())
        return l;
    const Regelwerk &rw = regelnDesTurniers(v, fuehrend);
    std::vector<const Turnier *> alle{&fuehrend};
    for (const Turnier *p : partnerturniere(v, fuehrend))
        alle.push_back(p);
    for (const Turnier *o : alle) {
        Teilergebnis te;
        te.turnierId = o->id;
        te.titel = name(*o);
        te.startgruppe = o->startgruppe;
        te.startklasse = o->startklasse;
        // Gesamtergebnis nur, wenn die Regel es gegenüber jedem anderen Turnier sagt.
        bool gesamt = alle.size() > 1;
        std::string f;
        for (const Turnier *x : alle)
            if (x != o) {
                std::string fx;
                gesamt = behaeltGesamt(rw, *o, *x, &fx) && gesamt;
                if (f.empty() || !gesamt)
                    f = fx;
            }
        te.lautGesamt = gesamt;
        te.fundstelle = praefix(rw) + " " + (f.empty() ? std::string("F I 7.1.10") : f);
        std::vector<int> nummern;
        for (const Meldung &m : fuehrend.meldungen)
            if (ursprungDerMeldung(fuehrend, m) == o->id)
                nummern.push_back(m.startnummer);
        te.zeilen = teilzeilen(g, nummern, gesamt);
        l.push_back(std::move(te));
    }
    return l;
}

std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend)
{
    if (!fuehrend.kombination.gesetzt())
        return {};
    return teilergebnisse(v, fuehrend,
                          fuehrend.runden.empty() ? Gesamtergebnis{}
                                                  : gesamtergebnisImTurnier(fuehrend, regelnDesTurniers(v, fuehrend)));
}

const Teilergebnis *teilergebnisVon(const std::vector<Teilergebnis> &l, int turnierId)
{
    for (const Teilergebnis &t : l)
        if (t.turnierId == turnierId)
            return &t;
    return nullptr;
}

std::string kombinationsvermerk(const Veranstaltung &v, const Turnier &t, bool englisch)
{
    const Turnier *f = t.kombination.gesetzt() ? &t : fuehrendesTurnier(v, t);
    if (!f)
        return {};
    const Regelwerk &rw = regelnDesTurniers(v, *f);
    std::vector<std::string> namen{"„" + name(*f) + "“"};
    for (const Turnier *p : partnerturniere(v, *f))
        namen.push_back("„" + name(*p) + "“");
    if (englisch) {
        // Ohne Titel: Bezeichnung englisch (Senior II C Latin), Titel bleiben wie erfasst.
        auto en = [](const Turnier &x) { return "“" + (x.titel.empty() ? englischeBezeichnung(bezeichnung(x)) : x.titel) + "”"; };
        std::vector<std::string> enNamen{en(*f)};
        for (const Turnier *p : partnerturniere(v, *f))
            enNamen.push_back(en(*p));
        std::string s = "Combined competition (" + fs(rw, "kombiniert") + "): " + verbinde(enNamen, " and ")
                        + " danced together, results determined separately (" + fs(rw, "ergebnis", "F I 7.1.10") + "). ";
        s += f->kombination.genehmigtVon.empty() ? "Approval: not recorded."
                                                 : "Approved by " + f->kombination.genehmigtVon
                                                       + (f->kombination.genehmigtAm.empty() ? std::string()
                                                                                             : " (" + f->kombination.genehmigtAm + ")")
                                                       + ".";
        return s;
    }
    std::string s = "Kombiniertes Turnier (" + fs(rw, "kombiniert") + "): " + verbinde(namen, " und ")
                    + " gemeinsam getanzt, Plätze getrennt ermittelt (" + fs(rw, "ergebnis", "F I 7.1.10") + "). ";
    s += f->kombination.genehmigtVon.empty()
             ? "Genehmigung: nicht vermerkt (" + fs(rw, "genehmigung") + ")."
             : "Genehmigt von " + f->kombination.genehmigtVon
                   + (f->kombination.genehmigtAm.empty() ? std::string() : " am " + f->kombination.genehmigtAm) + " ("
                   + fs(rw, "genehmigung") + ").";
    return s;
}

} // namespace tz

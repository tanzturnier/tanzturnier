#include "kern/phasenstand.h"

#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {

// Nur Bausteine, die in diesem Programmstand für die Facette umgesetzt sind;
// jede Kennung höchstens einmal je Facette.
void vermerke(Rundenschnappschuss &s, Facette f, const std::string &kennung,
              const std::vector<std::pair<std::string, std::string>> &parameter = {})
{
    if (kennung.empty())
        return;
    const Bausteinbeschreibung *k = findeBaustein(kennung);
    if (!k || !k->umgesetzt || k->facette != f)
        return;
    for (const Bausteinvermerk &b : s.bausteine)
        if (b.facette == f && b.kennung == kennung)
            return;
    s.bausteine.push_back({f, kennung, parameter});
}

void vermerke(Rundenschnappschuss &s, Facette f, const std::optional<Bausteinbezug> &b)
{
    if (b && !b->offen)
        vermerke(s, f, b->kennung, b->parameter);
}

} // namespace

namespace {

// Wertungsschema: das der Phase, wenn seine Auswertung die der Runde ist,
// sonst das erste mit dieser Auswertung (AJS-Runde in einer Kreuzphase:
// Wertungswahl ajs-geltung@1).
const Wertungsschema *schemaDerRunde(const Ablaufdaten &d, bool implizit, const Phase *p, const Runde &rd, const std::string &auswertung)
{
    if (const Wertungsschema *x = p ? d.wertung(p->wertung) : nullptr;
        x && x->auswertung
        && (x->auswertung->kennung == auswertung
            // Weitere AJS-Fassung (regeln.ajsWeitere) unter demselben Schema „ajs“
            || (erfassungsart(rd) == Erfassungsart::AjsWerte && x->erfassung == "ajsWerte" && !x->ajs.regeln.vorhanden)))
        return x;
    const auto w = std::find_if(d.wertungen.begin(), d.wertungen.end(), [&](const Wertungsschema &x) {
        return x.auswertung && x.auswertung->kennung == auswertung
               && !(implizit && x.ajs.regeln.vorhanden); // der eigene AJS-Block gilt nur im eigenen Ablauf
    });
    return w == d.wertungen.end() ? nullptr : &*w;
}

// Gleichstandsregeln des Wertungsschemas
void vermerkeGleichstand(Rundenschnappschuss &s, const Wertungsschema &w)
{
    for (const Bausteinbezug &g : w.gleichstand)
        if (!g.offen)
            vermerke(s, Facette::Gleichstand, g.kennung, g.parameter);
}

} // namespace

Rundenschnappschuss schnappschussAusRegelwerk(const Turnier &t, int ri, const Regelwerk &r)
{
    Rundenschnappschuss s;
    s.abgeleitet = true;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return s;
    const Runde &rd = t.runden[static_cast<std::size_t>(ri)];
    // Auswertung: wie werteRunde. Ein unlesbarer AJS-Block rechnet nicht; dann
    // kein Vermerk statt einer Kennung, die nicht gilt.
    const bool unlesbar = erfassungsart(rd) == Erfassungsart::AjsWerte && !rd.ajs.regelnUnlesbar.empty();
    const std::string auswertung = auswertungDerRunde(rd) && !unlesbar ? auswertungskennung(rd) : std::string();

    // Ablauf des Turniers wie in der Engine (ablaufDesTurniers: Schema 1 →
    // „einzel“, Schema 2 nach Art und Turnierform). Auch ein gesperrter Ablauf
    // ist der des Turniers; ohne Regelwerk (Platzhalter) keiner.
    const Ablaufbezug bezug = r.fehlt ? Ablaufbezug{} : ablaufDesTurniers(t, r);
    const Ablaufdefinition *a = bezug.ablauf;
    const Ablaufdaten *d = bezug.daten.get();
    const Phase *vorgabe = a ? a->phase(phaseDerRunde(t, ri)) : nullptr;
    const Phase *p = vorgabe ? &phaseMitWertung(*vorgabe, *d, rd) : nullptr;
    const Wertungsschema *w = a && !auswertung.empty() ? schemaDerRunde(*d, bezug.implizit, p, rd, auswertung) : nullptr;
    if (a)
        s.ablauf = a->name;
    if (w)
        s.wertung = w->name;
    vermerke(s, Facette::Auswertung, auswertung, w && w->auswertung ? w->auswertung->parameter
                                                                      : std::vector<std::pair<std::string, std::string>>{});
    if (a) {
        vermerke(s, Facette::Planung, a->planung);
        if (w && w->name != (vorgabe ? vorgabe->wertung : std::string()))
            vermerke(s, Facette::Planung, a->wertungswahl);
    }
    if (p) {
        vermerke(s, Facette::Startfolge, p->startfolge);
        vermerke(s, Facette::Auswahl, p->auswahl);
        vermerke(s, Facette::Platzierung, p->ausgeschiedene);
    }
    if (w)
        vermerkeGleichstand(s, *w);
    return s;
}

void ergaenzePhasenstand(Veranstaltung &v)
{
    for (Turnier &t : v.turniere) {
        const Regelwerk &r = regelnDesTurniers(v, t);
        // Erst alles ableiten, dann setzen: die Ableitung einer Runde hängt von
        // der Lage der anderen ab (Hoffnungsrunde, Platzierungsrunde).
        const int n = static_cast<int>(t.runden.size());
        std::vector<std::string> phasen;
        std::vector<Phasentyp> typen;
        std::vector<Rundenschnappschuss> schnappschuesse;
        for (int i = 0; i < n; ++i) {
            phasen.push_back(phaseDerRunde(t, i));
            typen.push_back(phasentypDerRunde(t.runden[static_cast<std::size_t>(i)]));
            schnappschuesse.push_back(schnappschussAusRegelwerk(t, i, r));
        }
        for (int i = 0; i < n; ++i) {
            Runde &rd = t.runden[static_cast<std::size_t>(i)];
            // Die letzte Runde ist noch offen: Sichtung hängt an Vorgabe und
            // Starterfeld, die Hoffnungsrunde an der Folgerunde. Festgehalten
            // würde sie beim Weiterarbeiten anders rechnen als abgeleitet.
            // Sie bleibt leer (= abgeleitet), außer einer Platzierungsrunde,
            // deren Phase nur an der Rundenart hängt.
            if (i == n - 1 && typen[static_cast<std::size_t>(i)] != Phasentyp::Platzierung)
                continue;
            if (rd.phase.empty())
                rd.phase = phasen[static_cast<std::size_t>(i)];
            if (!rd.phasentyp)
                rd.phasentyp = typen[static_cast<std::size_t>(i)];
            if (rd.schnappschuss.leer())
                rd.schnappschuss = std::move(schnappschuesse[static_cast<std::size_t>(i)]);
        }
    }
}

std::string schnappschussText(const Rundenschnappschuss &s)
{
    if (s.leer())
        return {};
    std::string x = s.ablauf + "|" + s.wertung + "|" + (s.abgeleitet ? "abgeleitet" : "festgehalten");
    for (const Bausteinvermerk &b : s.bausteine) {
        x += "|" + std::string(facettenName(b.facette)) + ":" + b.kennung;
        for (const auto &[name, wert] : b.parameter)
            x += ";" + name + "=" + wert;
    }
    return x;
}

} // namespace tz

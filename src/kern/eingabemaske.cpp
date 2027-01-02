#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>

namespace tz {

namespace {

std::size_t spalteVon(const Turnier &t, const Runde &r, int wertungsrichterId)
{
    const auto &wr = effektiveWertungsrichter(t, r);
    return static_cast<std::size_t>(std::find(wr.begin(), wr.end(), wertungsrichterId) - wr.begin());
}

} // namespace

// --- Eingabe nach jedem Tanz ---------------------------------------------------

Zettelzustand tanzzettelzustand(const Turnier &t, const Runde &r, int id, int tanz)
{
    const auto &taenze = effektiveTaenze(t, r);
    const std::size_t spalte = spalteVon(t, r, id), d = static_cast<std::size_t>(tanz);
    if (tanz < 0 || d >= taenze.size() || d >= r.wertungen.size() || spalte >= effektiveWertungsrichter(t, r).size())
        return Zettelzustand::Offen;
    if (erfassungsart(r) == Erfassungsart::Plaetze) {
        if (r.startnummern.empty() || r.wertungen[d].size() != r.startnummern.size())
            return Zettelzustand::Offen;
        for (std::size_t s = 0; s < r.wertungen[d].size(); ++s) {
            const auto &zeile = r.wertungen[d][s];
            if ((spalte >= zeile.size() || zeile[spalte] == 0) && !feldDurchAusfall(r, tanz, static_cast<int>(s))
                && !feldIstLift(t, r, tanz, static_cast<int>(s), static_cast<int>(spalte)))
                return Zettelzustand::Offen;
        }
        for (const Zettelmangel &m : zettelmaengel(t, r, id))
            if (m.tanz == tanz)
                return Zettelzustand::Fehlerhaft;
        return Zettelzustand::Fertig;
    }
    const bool ganz = std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) != r.erfassteZettel.end();
    if (!ganz && std::find(r.erfassteTanzzettel.begin(), r.erfassteTanzzettel.end(), Tanzzettel{id, taenze[d]}) == r.erfassteTanzzettel.end())
        return Zettelzustand::Offen;
    for (const Kreuzabweichung &x : kreuzabweichungen(t, r, id))
        if (x.tanz == tanz)
            return Zettelzustand::Abweichend;
    return Zettelzustand::Fertig;
}

Zettelzustand tanzzustand(const Turnier &t, const Runde &r, int tanz)
{
    const auto &wr = effektiveWertungsrichter(t, r);
    Zettelzustand z = wr.empty() ? Zettelzustand::Offen : Zettelzustand::Fertig;
    bool offen = false;
    for (int id : wr) {
        const Zettelzustand x = tanzzettelzustand(t, r, id, tanz);
        if (x == Zettelzustand::Fehlerhaft) // gleich zeigen, auch wenn andere noch fehlen
            return x;
        offen = offen || x == Zettelzustand::Offen;
        if (x == Zettelzustand::Abweichend)
            z = x;
    }
    return offen ? Zettelzustand::Offen : z;
}

void uebernehmeTanzzettel(const Turnier &t, Runde &r, int id, int tanz)
{
    const auto taenze = effektiveTaenze(t, r);
    if (r.eingabeart == Eingabeart::Kreuzsumme && r.maske == Eingabemaske::Summenzettel) { // der ganze Zettel
        const auto &ids = effektiveWertungsrichter(t, r);
        if (std::find(ids.begin(), ids.end(), id) != ids.end() && std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) == r.erfassteZettel.end())
            r.erfassteZettel.push_back(id);
        return;
    }
    if (tanz < 0 || tanz >= static_cast<int>(taenze.size()) || spalteVon(t, r, id) >= effektiveWertungsrichter(t, r).size()
        || tanzzettelzustand(t, r, id, tanz) != Zettelzustand::Offen)
        return;
    r.erfassteTanzzettel.push_back({id, taenze[static_cast<std::size_t>(tanz)]});
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d)
        if (tanzzettelzustand(t, r, id, d) == Zettelzustand::Offen)
            return;
    setzeZettelErfasst(r, id, true); // räumt die Tanzzettel weg
}

std::vector<Ausfallkreuz> ausfallkreuze(const Turnier &t, const Runde &r, int id, bool ganzeRunde)
{
    std::vector<Ausfallkreuz> l;
    const std::size_t spalte = spalteVon(t, r, id);
    if (erfassungsart(r) != Erfassungsart::Kreuze)
        return l;
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        for (const Rundenausfall &a : r.ausfaelle)
            if (a.startnummer == r.startnummern[s] && a.art != Ausfallart::Disqualifikation && (!ganzeRunde || a.abTanz <= 0))
                for (std::size_t d = static_cast<std::size_t>(std::max(0, a.abTanz)); d < r.wertungen.size(); ++d)
                    if (s < r.wertungen[d].size() && spalte < r.wertungen[d][s].size() && r.wertungen[d][s][spalte] != 0)
                        l.push_back({static_cast<int>(d), static_cast<int>(s)});
    return l;
}

std::vector<Ausfallkreuz> umsetzbareKreuze(const Turnier &t, const Runde &r, int id)
{
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return {};
    if (erfassungsart(r) != Erfassungsart::Kreuze || r.eingabeart != Eingabeart::Einzelkreuze || !zettelErfasst(t, r, id))
        return {};
    return ausfallkreuze(t, r, id);
}

std::vector<int> kreuzempfaenger(const Turnier &t, const Runde &r, int id, int tanz)
{
    std::vector<int> l;
    const std::size_t spalte = spalteVon(t, r, id);
    if (tanz < 0 || tanz >= static_cast<int>(r.wertungen.size()))
        return l;
    const auto &zeilen = r.wertungen[static_cast<std::size_t>(tanz)];
    for (std::size_t s = 0; s < r.startnummern.size() && s < zeilen.size(); ++s)
        if (spalte < zeilen[s].size() && zeilen[s][spalte] == 0 && !feldDurchAusfall(r, tanz, static_cast<int>(s)))
            l.push_back(r.startnummern[s]);
    return l;
}

std::string setzeKreuzeUm(const Veranstaltung &v, Turnier &t, int ri, int id, const std::vector<Kreuztausch> &tausch,
                          const std::string &angeordnetVon, const std::string &jetzt)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return satz("Die Runde gibt es nicht.");
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return satz("Das Turnier ist abgeschlossen. Änderungen nur nach „Korrektur: Turnier wieder öffnen …“.");
    if (angeordnetVon.empty())
        return satz("Es fehlt, wer die Änderung angeordnet hat.");
    if (tausch.empty())
        return satz("Es ist kein Kreuz zum Umsetzen gewählt.");
    Runde neu = t.runden[static_cast<std::size_t>(ri)]; // erst an einer Kopie: alle oder keins
    const std::size_t spalte = spalteVon(t, neu, id);
    const auto &taenze = effektiveTaenze(t, neu);
    const auto stelle = [&neu](int nr) {
        return static_cast<std::size_t>(std::find(neu.startnummern.begin(), neu.startnummern.end(), nr) - neu.startnummern.begin());
    };
    std::string was;
    for (const Kreuztausch &k : tausch) {
        const auto falsch = umsetzbareKreuze(t, neu, id);
        const auto frei = kreuzempfaenger(t, neu, id, k.tanz);
        if (std::none_of(falsch.begin(), falsch.end(), [&](const Ausfallkreuz &x) {
                return x.tanz == k.tanz && neu.startnummern[static_cast<std::size_t>(x.starter)] == k.von;
            }))
            return satz("Bei Nr. %1 steht kein Kreuz, das sich umsetzen lässt.", k.von);
        if (std::find(frei.begin(), frei.end(), k.nach) == frei.end())
            return satz("Nr. %1 kann das Kreuz nicht bekommen: Das Paar tanzt dort nicht oder hat schon eins.", k.nach);
        auto &zeilen = neu.wertungen[static_cast<std::size_t>(k.tanz)];
        zeilen[stelle(k.von)][spalte] = 0;
        zeilen[stelle(k.nach)][spalte] = 1;
        was += (was.empty() ? "" : "; ") + satz("%1 Nr. %2 → Nr. %3", taenze[static_cast<std::size_t>(k.tanz)], k.von, k.nach);
    }
    t.runden[static_cast<std::size_t>(ri)] = std::move(neu);
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    unterlagenVeraltet(t);
    vermerke(t, jetzt, "Chairperson",
             satz("%1, Wertungsrichter %2: Kreuze für Paare, die nicht getanzt haben, nach der Abgabe umgesetzt: %3. Angeordnet von %4, "
                  "das neue Paar nannte der Wertungsrichter.",
                  rundenName(t, ri), w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(spalte)), was, angeordnetVon));
    return {};
}

// --- Kreuzsummen je Wertungsrichter --------------------------------------------

int zettelsumme(const Runde &r, int id, int startnummer)
{
    for (const Zettelsumme &z : r.zettelsummen)
        if (z.wertungsrichterId == id && z.startnummer == startnummer)
            return z.summe;
    return -1;
}

void setzeZettelsumme(const Turnier &t, Runde &r, int id, int startnummer, int summe)
{
    std::erase_if(r.zettelsummen, [&](const Zettelsumme &z) { return z.wertungsrichterId == id && z.startnummer == startnummer; });
    if (summe >= 0)
        r.zettelsummen.push_back({id, startnummer, summe});
    std::erase(r.erfassteZettel, id); // eine Bestätigung galt den bisherigen Zahlen
    rechneZettelsummen(t, r);
}

bool summenzettelVoll(const Runde &r, int id)
{
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        if (zettelsumme(r, id, r.startnummern[s]) < 0 && !feldDurchAusfall(r, 0, static_cast<int>(s)))
            return false;
    return !r.startnummern.empty();
}

bool summenzettelErfasst(const Turnier &t, const Runde &r, int id)
{
    int summe = 0;
    for (int nr : r.startnummern)
        summe += std::max(0, zettelsumme(r, id, nr));
    // Falsche Summe: erst nach der Bestätigung (Strg+Eingabe), sonst ginge „Weiter“ am angehaltenen Zettel vorbei (G-A14).
    const int soll = r.zuQualifizieren * static_cast<int>(effektiveTaenze(t, r).size());
    return summenzettelVoll(r, id)
           && (soll <= 0 || (r.ausfaelle.empty() ? summe == soll : summe <= soll)
               || std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) != r.erfassteZettel.end());
}

void rechneZettelsummen(const Turnier &t, Runde &r)
{
    if (r.maske != Eingabemaske::Summenzettel || r.eingabeart != Eingabeart::Kreuzsumme)
        return;
    const auto &wr = effektiveWertungsrichter(t, r);
    r.kreuzsummen.assign(r.startnummern.size(), -1);
    for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
        int summe = 0;
        for (int id : wr) {
            const int x = zettelsumme(r, id, r.startnummern[s]);
            summe = x < 0 || summe < 0 ? -1 : summe + x;
        }
        if (!wr.empty())
            r.kreuzsummen[s] = summe;
    }
}

// --- Zwischenrechnung der Platzierungsrunde -------------------------------------

namespace {

using Spalten = std::vector<std::vector<Majoritaetszelle>>; // je Paar und Platz

Spalten zaehleMajoritaet(const TanzWertungen &w)
{
    const std::size_t n = w.size();
    Spalten spalten(n, std::vector<Majoritaetszelle>(n));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t c = 0; c < n; ++c)
            for (int platz : w[i])
                if (platz > 0 && platz <= static_cast<int>(c) + 1) {
                    ++spalten[i][c].anzahl;
                    spalten[i][c].summe += platz;
                }
    return spalten;
}

// Regeln 5 bis 8: Paare mit Mehrheit in Spalte c trennen; wer gleichauf bleibt, geht in die nächste Spalte.
// `bis`: je Paar die letzte Spalte, auf die es ankam.
void trenne(Spalten &spalten, std::vector<std::size_t> &bis, const std::vector<std::size_t> &gruppe, std::size_t c)
{
    std::map<std::pair<int, int>, std::vector<std::size_t>> gleiche;
    std::map<int, int> jeAnzahl;
    for (std::size_t i : gruppe) {
        bis[i] = c;
        gleiche[{-spalten[i][c].anzahl, spalten[i][c].summe}].push_back(i);
        ++jeAnzahl[spalten[i][c].anzahl];
    }
    for (std::size_t i : gruppe)
        spalten[i][c].mitSumme = jeAnzahl[spalten[i][c].anzahl] > 1;
    for (const auto &[wert, g] : gleiche)
        if (g.size() > 1 && c + 1 < spalten.size())
            trenne(spalten, bis, g, c + 1);
}

void markiereEntschiedene(Spalten &spalten, std::size_t mehrheit)
{
    const std::size_t n = spalten.size();
    std::vector<std::size_t> bis(n, n - 1);
    std::vector<std::size_t> uebrig(n);
    for (std::size_t i = 0; i < n; ++i)
        uebrig[i] = i;
    for (std::size_t c = 0; c < n && !uebrig.empty(); ++c) {
        std::vector<std::size_t> gruppe, rest;
        for (std::size_t i : uebrig)
            (static_cast<std::size_t>(spalten[i][c].anzahl) >= mehrheit ? gruppe : rest).push_back(i);
        if (!gruppe.empty())
            trenne(spalten, bis, gruppe, c);
        uebrig = std::move(rest);
    }
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t c = bis[i] + 1; c < n; ++c)
            spalten[i][c].entschieden = true;
}

} // namespace

Tanzrechnung rechneTanz(const Turnier &t, const Runde &r, int tanz)
{
    Tanzrechnung x;
    if (erfassungsart(r) != Erfassungsart::Plaetze || tanz < 0)
        return x;
    // Eingesetzte Ausfälle und Lifts, auch solange die Runde noch unvollständig ist.
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    if (tanz >= static_cast<int>(e.wertungen.size()))
        return x;
    const TanzWertungen &w = e.wertungen[static_cast<std::size_t>(tanz)];
    const std::size_t n = r.startnummern.size();
    if (w.size() != n || n == 0)
        return x;
    x.spalten = zaehleMajoritaet(w);
    markiereEntschiedene(x.spalten, effektiveWertungsrichter(t, r).size() / 2 + 1);
    if (tanzzustand(t, r, tanz) == Zettelzustand::Fertig)
        x.plaetze = werteTanz(w);
    for (std::size_t i = 0; i < n; ++i) // nie auf der Fläche: ohne Platz (steht hinter allen, die übrigen bleiben)
        if (nieGestartet(t, r.startnummern[i])) {
            x.spalten[i].assign(n, {});
            if (!x.plaetze.empty())
                x.plaetze[i] = 0;
        }
    return x;
}

// --- Vorgabe ---------------------------------------------------------------------

bool offeneWertungErlaubt(const Turnier &t, const Regelwerk &regeln)
{
    if (verbandDesTurniers(t) == Verband::TAF) // offen oder geschlossen (H.8); „DM“ und „DC“ meinen dort anderes
        return true;
    // Eigener Ablauf (Formation G I 17.2, JMC I 19.2): Das Wertungsschema sagt, ob offen gewertet wird, auch bei
    // der DM. F I 6.7.5 gilt nur für die Paarwettbewerbe.
    if (!regeln.fehlt)
        if (const Ablaufbezug b = ablaufDesTurniers(t, regeln, false); !b.implizit && b.ablauf)
            for (const Phase &p : b.ablauf->phasen)
                if (p.typ == Phasentyp::Platzierung)
                    if (const Wertungsschema *w = regeln.ablaeufe.wertung(p.wertung); w && (w->bekanntgabe == "offen" || w->bekanntgabe == "wahl"))
                        return true;
    return !vomDtvVergeben(t.turnierform) && t.turnierform != "GM";
}

Eingabemaske maskeWieZuletzt(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const Runde *zuletzt = nullptr;
    for (const Turnier &x : v.turniere)
        if (x.id != t.id)
            for (const Runde &y : x.runden)
                if (!y.beendet.empty() && y.eingabe == Eingabeweg::Papier && erfassungsart(y) == erfassungsart(r)
                    && y.eingabeart == r.eingabeart && (!zuletzt || y.beendet > zuletzt->beendet))
                    zuletzt = &y;
    if (!zuletzt)
        return r.maske;
    return zuletzt->maske == Eingabemaske::TanzOffen && !offeneWertungErlaubt(t, regelnDesTurniers(v, t)) ? Eingabemaske::Tanz : zuletzt->maske;
}

} // namespace tz

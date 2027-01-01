// Ablaufplan: Graph und Layout aus den Ablaufdaten (kern/ablaufplan.h).
#include "kern/ablaufplan.h"
#include "kern/satz.h"

#include "kern/begriffe.h"
#include "kern/formation.h"
#include "kern/regelwerk.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>

namespace tz {

namespace {

std::string q(const std::string &s) { return "„" + s + "“"; }

// Zahl der Zeichen (UTF-8-Codepunkte), für Umbruch und geschätzte Breiten.
std::size_t zeichen(const std::string &s)
{
    std::size_t n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80)
            ++n;
    return n;
}

// Wortweiser Umbruch nach Zeichenzahl (deterministisch, ohne Schriftmaße).
std::vector<std::string> umbrechen(const std::string &text, std::size_t breite)
{
    std::vector<std::string> zeilen;
    std::string zeile;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t ende = text.find(' ', pos);
        if (ende == std::string::npos)
            ende = text.size();
        const std::string wort = text.substr(pos, ende - pos);
        if (!zeile.empty() && zeichen(zeile) + 1 + zeichen(wort) > breite) {
            zeilen.push_back(zeile);
            zeile = wort;
        } else {
            zeile += (zeile.empty() ? "" : " ") + wort;
        }
        pos = ende + 1;
    }
    if (!zeile.empty() || zeilen.empty())
        zeilen.push_back(zeile);
    return zeilen;
}

std::string verbinde(const std::vector<std::string> &l, const std::string &trenner)
{
    std::string s;
    for (const auto &x : l)
        s += (s.empty() ? "" : trenner) + x;
    return s;
}

// Feste Texte: Übersetzung der Vorlage, dann Starterbezeichnung, dann Werte.
class Texte {
public:
    explicit Texte(const Planoptionen &o)
        : m_o(o)
    {
    }

    std::string t(const char *deutsch) const { return f(deutsch, {}); }

    std::string f(const char *deutsch, std::initializer_list<std::string> werte) const
    {
        std::string vorlage = m_o.uebersetze ? m_o.uebersetze(deutsch) : std::string(deutsch);
        if (!m_o.bezeichnung.standard())
            vorlage = mitStarterbezeichnung(vorlage, m_o.bezeichnung, m_o.englisch);
        const std::vector<std::string> w(werte);
        std::string s;
        for (std::size_t i = 0; i < vorlage.size(); ++i) {
            if (vorlage[i] == '%' && i + 1 < vorlage.size() && vorlage[i + 1] >= '1' && vorlage[i + 1] <= '9') {
                const std::size_t k = static_cast<std::size_t>(vorlage[i + 1] - '1');
                if (k < w.size()) {
                    s += w[k];
                    ++i;
                    continue;
                }
            }
            s += vorlage[i];
        }
        return s;
    }

    // Anzahl mit Einzahl/Mehrzahl („1 Paar“, „3 Paare“).
    std::string paare(int n) const { return n == 1 ? t("1 Paar") : f("%1 Paare", {std::to_string(n)}); }

    bool englisch() const { return m_o.englisch; }

private:
    const Planoptionen &m_o;
};

// Phasenname aus der Datei, englisch über die Begriffstabelle (unbekannte bleiben, wie erfasst).
std::string anzeigename(const Texte &tx, const Phase *p, const std::string &id)
{
    const std::string name = p && !p->name.empty() ? p->name : id;
    if (!tx.englisch())
        return name;
    return englischerRundenname(name);
}

std::string bereichText(const Texte &tx, const Zahlbedingung &z)
{
    if (z.gleich >= 0)
        return tx.f("genau %1", {std::to_string(z.gleich)});
    if (z.ab >= 0 && z.bis >= 0)
        return tx.f("%1 bis %2", {std::to_string(z.ab), std::to_string(z.bis)});
    if (z.ab >= 0)
        return tx.f("ab %1", {std::to_string(z.ab)});
    return tx.f("bis %1", {std::to_string(z.bis)});
}

// Lesbarer Text eines benannten Ausgangs; `baustein` = Planungs- bzw. Auswahlbaustein.
std::string ausgangText(const Texte &tx, const std::string &baustein, const std::string &ausgang)
{
    const bool planung = baustein == "einzel-tso-runden@1" || baustein == "wdsf-open-runden@1";
    if (planung && ausgang == "endrunde")
        return tx.t("wenige Paare: gleich Endrunde");
    if (planung && ausgang == "vorrunde")
        return tx.t("mehr Paare: Vorrunde");
    if (baustein == "einzel-tso-schnitt@1") {
        if (ausgang == "zwischenrunde")
            return tx.t("Schnitt: weitere Zwischenrunde");
        if (ausgang == "endrunde")
            return tx.t("Schnitt: Endrunde");
        if (ausgang == "entscheidung")
            return tx.t("Schnitt nicht eindeutig");
    }
    if (baustein == "kreuzmehrheit@1" && ausgang == "entscheidung")
        return tx.t("Mehrheit nicht eindeutig");
    return tx.f("Ausgang %1", {q(ausgang)});
}

std::string bedingungText(const Texte &tx, const Ablaufdefinition &a, const Bedingung &b, const std::string &baustein)
{
    if (b.sonst)
        return tx.t("sonst");
    std::vector<std::string> teile;
    if (!b.ausgang.empty())
        teile.push_back(ausgangText(tx, baustein, b.ausgang));
    if (b.starter.gesetzt())
        teile.push_back(tx.f("%1 Paare", {bereichText(tx, b.starter)}));
    if (b.gewaehlt.gesetzt())
        teile.push_back(tx.f("gewählt: %1", {bereichText(tx, b.gewaehlt)}));
    if (b.uebrige.gesetzt())
        teile.push_back(tx.f("übrig: %1", {bereichText(tx, b.uebrige)}));
    if (!b.getanztPhase.empty())
        teile.push_back(tx.f("%1 getanzt: %2", {anzeigename(tx, a.phase(b.getanztPhase), b.getanztPhase),
                                                 bereichText(tx, b.getanzt)}));
    if (!b.turnierformen.empty())
        teile.push_back(tx.f("Turnierform %1", {verbinde(b.turnierformen, ", ")}));
    if (!b.wertungen.empty())
        teile.push_back(tx.f("Wertung %1", {verbinde(b.wertungen, tx.t(" oder "))}));
    if (teile.empty())
        return tx.t("immer");
    return verbinde(teile, ", ");
}

std::string feldText(const Texte &tx, const std::string &feld)
{
    if (feld == "alle")
        return tx.t("alle");
    if (feld == "gewaehlte")
        return tx.t("gewählte");
    if (feld == "uebrige")
        return tx.t("übrige");
    return feld;
}

std::string durchText(const Texte &tx, const std::string &durch)
{
    if (durch.empty() || durch == "turnierleiter")
        return tx.t("Turnierleiter");
    if (durch == "schnittgrenze")
        return tx.t("Turnierleitung (Schnittgrenze)");
    if (durch == "chairperson")
        return tx.t("Chairperson");
    if (durch == "veranstalter")
        return tx.t("Veranstalter");
    if (durch == "gleichstandPlatzEins")
        return tx.t("Zuständige bei Gleichstand um Platz 1");
    return durch;
}

std::string bezugText(const Texte &tx, const std::optional<Bausteinbezug> &b)
{
    if (!b)
        return {};
    if (b->kennung.empty())
        return tx.t("offen");
    return b->offen ? tx.f("%1 (offen)", {b->kennung}) : b->kennung;
}

struct Bau {
    const Ablaufdaten &d;
    const Ablaufdefinition &a;
    const Regelwerk *regeln;
    Texte tx;
    Ablaufplan p;
    std::map<std::string, int> phasenknoten;

    int neuerKnoten(Planknoten k)
    {
        p.knoten.push_back(std::move(k));
        return static_cast<int>(p.knoten.size()) - 1;
    }

    std::string name(const std::string &id) const { return anzeigename(tx, a.phase(id), id); }

    // Gleiche Quelle und gleiches Ziel: eine Kante. Ein weiterer Übergang dorthin
    // kommt als Alternative („oder: …“) dazu, Angaben der Rundentabelle als Zusatz.
    void kante(int von, int nach, std::vector<std::string> zeilen, const std::string &feld, bool entscheidung,
               bool planung, bool alternative = true)
    {
        if (von < 0 || nach < 0)
            return;
        for (Plankante &k : p.kanten)
            if (k.von == von && k.nach == nach && k.entscheidung == entscheidung) {
                bool erste = true;
                for (auto &z : zeilen) {
                    if (std::find(k.beschriftung.begin(), k.beschriftung.end(), z) != k.beschriftung.end())
                        continue;
                    k.beschriftung.push_back(erste && alternative && !k.beschriftung.empty() ? tx.f("oder: %1", {z}) : z);
                    erste = false;
                }
                k.planung = k.planung && planung;
                if (k.feld.empty())
                    k.feld = feld;
                return;
            }
        Plankante k;
        k.von = von;
        k.nach = nach;
        k.beschriftung = std::move(zeilen);
        k.feld = feld;
        k.entscheidung = entscheidung;
        k.planung = planung;
        p.kanten.push_back(std::move(k));
    }

    std::string wiederholungsText(const Phase &ph) const
    {
        if (!ph.wiederholbar)
            return tx.t("wiederholt sich");
        if (ph.hoechstens > 0)
            return tx.f("wiederholbar, höchstens %1-mal", {std::to_string(ph.hoechstens)});
        if (ph.hoechstensAusRegeln) {
            if (regeln && !regeln->regeln.runden.zwischenrundenHoechstens.empty()) {
                const auto &g = regeln->regeln.runden.zwischenrundenHoechstens;
                std::string s = tx.f("wiederholbar, höchstens %1-mal", {std::to_string(g.front().hoechstens)});
                std::vector<std::string> weitere;
                for (std::size_t i = 1; i < g.size(); ++i)
                    weitere.push_back(tx.f("ab %1 Paaren %2", {std::to_string(g[i].abPaare), std::to_string(g[i].hoechstens)}));
                if (!weitere.empty())
                    s += " (" + verbinde(weitere, ", ") + ")";
                return s;
            }
            return tx.t("wiederholbar, Höchstzahl aus den Regeln");
        }
        return tx.t("wiederholbar");
    }

    void markiereWiederholung(int knoten, const Phase &ph, const std::string &wenn)
    {
        Planknoten &k = p.knoten[static_cast<std::size_t>(knoten)];
        k.wiederholbar = true;
        k.wiederholung = wiederholungsText(ph);
        if (!wenn.empty()) {
            const std::string z = tx.f("erneut: %1", {wenn});
            if (std::find(k.zeilen.begin(), k.zeilen.end(), z) == k.zeilen.end())
                k.zeilen.push_back(z);
        }
    }

    Planknoten phasenKnoten(const Phase &ph)
    {
        Planknoten k;
        k.id = "phase:" + ph.id;
        k.art = Planknotenart::Phase;
        k.typ = ph.typ;
        k.phase = ph.id;
        k.titel = name(ph.id);
        k.offen = ph.offen;
        k.wertung = ph.wertung;
        k.hoechstens = ph.hoechstens;
        k.hoechstensAusRegeln = ph.hoechstensAusRegeln;
        k.zeilen.push_back(ph.typ == Phasentyp::Auswahl       ? tx.t("Auswahlrunde")
                           : ph.typ == Phasentyp::Platzierung ? tx.t("Platzierungsrunde")
                                                              : tx.t("Sichtungsrunde"));
        for (const Phase *v : phasenvarianten(ph)) {
            if (v->wertung.empty())
                continue;
            std::string w = v->wertung;
            if (const Wertungsschema *s = d.wertung(v->wertung)) {
                if (s->auswertung && !s->auswertung->kennung.empty()) {
                    w += " (" + s->auswertung->kennung + ")";
                    k.bausteine.push_back(s->auswertung->kennung);
                } else if (s->offen || (s->auswertung && s->auswertung->offen)) {
                    w += " (" + tx.t("offen") + ")";
                }
            }
            k.zeilen.push_back(tx.f(v == &ph ? "Wertung: %1" : "oder Wertung: %1", {w}));
            if (v != &ph && v->auswahl && ph.auswahl && v->auswahl->kennung != ph.auswahl->kennung) {
                k.zeilen.push_back(tx.f("damit Auswahl: %1", {bezugText(tx, v->auswahl)}));
                k.bausteine.push_back(v->auswahl->kennung);
            }
        }
        if (ph.auswahl) {
            k.zeilen.push_back(tx.f("Auswahl: %1", {bezugText(tx, ph.auswahl)}));
            if (!ph.auswahl->kennung.empty())
                k.bausteine.push_back(ph.auswahl->kennung);
        }
        if (ph.startfolge) {
            k.zeilen.push_back(tx.f("Startfolge: %1", {bezugText(tx, ph.startfolge)}));
            if (!ph.startfolge->kennung.empty())
                k.bausteine.push_back(ph.startfolge->kennung);
        }
        const Kreuzvorgabe &kv = ph.kreuzvorgabe;
        if (kv.art == "tabelle")
            k.zeilen.push_back(tx.t("Kreuze nach Tabelle"));
        else if (kv.art == "anteil")
            k.zeilen.push_back(tx.f("Kreuze: %1/%2 der Paare", {std::to_string(kv.zaehler), std::to_string(kv.nenner)}));
        else if (kv.art == "fest")
            k.zeilen.push_back(tx.f("Kreuze: fest %1", {std::to_string(kv.fest)}));
        if (ph.auswahl && ph.auswahl->kennung == kZielzahl) {
            const int weiter = zahlParameter(*ph.auswahl, "weiter"), runden = zahlParameter(*ph.auswahl, "runden");
            k.zeilen.push_back(weiter > 0 ? tx.f("weiter: %1, bei Gleichstand mehr", {std::to_string(weiter)}) : tx.t("alle kommen weiter"));
            if (runden > 1)
                k.zeilen.push_back(tx.f("Kreuze aus %1 Runden zusammengezählt", {std::to_string(runden)}));
        }
        if (ph.typ == Phasentyp::Platzierung) {
            if (!ph.anschliessendAn.empty())
                k.zeilen.push_back(tx.f("Plätze anschließend an %1", {name(ph.anschliessendAn)}));
            else if (ph.plaetzeAb > 0)
                k.zeilen.push_back(tx.f("Plätze ab %1", {std::to_string(ph.plaetzeAb)}));
        }
        if (ph.mindestStarter > 0)
            k.zeilen.push_back(tx.f("mindestens %1", {tx.paare(ph.mindestStarter)}));
        if (ph.hoechstensStarter > 0)
            k.zeilen.push_back(tx.f("höchstens %1", {tx.paare(ph.hoechstensStarter)}));
        if (ph.ausgeschiedene)
            k.zeilen.push_back(tx.f("Ausgeschiedene: %1", {bezugText(tx, ph.ausgeschiedene)}));
        if (ph.offen)
            k.zeilen.push_back(tx.t("Status offen"));
        if (ph.wiederholbar) {
            k.wiederholbar = true;
            k.wiederholung = wiederholungsText(ph);
        }
        return k;
    }

    // Entscheidungsknoten zu einem Ziel „entscheidung“; `phase` leer = Einstieg.
    int entscheidungsKnoten(const Ziel &z, const std::string &phase, std::size_t uebergang)
    {
        Planknoten k;
        k.id = "entscheidung:" + phase + ":" + std::to_string(uebergang);
        k.art = Planknotenart::Entscheidung;
        k.phase = phase;
        k.titel = tx.t("Entscheidung");
        k.durch = z.durch;
        k.optionen = z.optionen;
        k.begruendungPflicht = z.begruendungPflicht;
        k.zeilen.push_back(tx.f("durch %1", {durchText(tx, z.durch)}));
        if (z.optionen.empty()) {
            k.zeilen.push_back(tx.t("legt die Zahl der Weiterkommenden fest"));
        } else {
            std::vector<std::string> o;
            for (const auto &id : z.optionen)
                o.push_back(id == phase ? tx.f("%1 (erneut)", {name(id)}) : name(id));
            k.zeilen.push_back(tx.f("wählt: %1", {verbinde(o, ", ")}));
        }
        if (z.begruendungPflicht)
            k.zeilen.push_back(tx.t("Begründung ist Pflicht"));
        return neuerKnoten(std::move(k));
    }

    // Kanten eines Übergangs (Start oder `weiter`) von Knoten `von`.
    void uebergang(int von, const Uebergang &u, const std::string &baustein, const std::string &phase,
                   std::size_t index, std::map<std::size_t, int> &entscheidungen)
    {
        const std::string wenn = bedingungText(tx, a, u.wenn, baustein);
        std::vector<std::string> ziele;
        for (const Ziel &z : u.ziele)
            if (z.ziel != kZielEntscheidung && z.ziel != phase)
                ziele.push_back(z.ziel);
        for (const Ziel &z : u.ziele) {
            if (z.ziel == kZielEntscheidung) {
                const int e = entscheidungen.at(index);
                kante(von, e, {wenn}, {}, false, false);
                for (const auto &o : z.optionen) {
                    if (o == phase) {
                        if (const Phase *ph = a.phase(phase))
                            markiereWiederholung(von, *ph, tx.t("nach Wahl der Turnierleitung"));
                        continue;
                    }
                    if (const auto it = phasenknoten.find(o); it != phasenknoten.end())
                        kante(e, it->second, {tx.t("nach Wahl")}, {}, true, false);
                }
                continue;
            }
            if (!phase.empty() && z.ziel == phase) {
                if (const Phase *ph = a.phase(phase))
                    markiereWiederholung(von, *ph, wenn);
                continue;
            }
            const auto it = phasenknoten.find(z.ziel);
            if (it == phasenknoten.end())
                continue;
            std::vector<std::string> zeilen{wenn};
            if (!z.feld.empty())
                zeilen.push_back(tx.f("Feld: %1", {feldText(tx, z.feld)}));
            if (ziele.size() > 1) {
                std::vector<std::string> andere;
                for (const auto &x : ziele)
                    if (x != z.ziel)
                        andere.push_back(name(x));
                zeilen.push_back(tx.f("zugleich mit %1", {verbinde(andere, ", ")}));
            }
            if (u.uebrige) {
                // Platz derer, die hier enden: am Quellknoten (kurze Kantenbeschriftung).
                Planknoten &k = p.knoten[static_cast<std::size_t>(von)];
                const std::string zeile = tx.f("Übrige: %1", {bezugText(tx, u.uebrige)});
                if (std::find(k.zeilen.begin(), k.zeilen.end(), zeile) == k.zeilen.end())
                    k.zeilen.push_back(zeile);
                if (!u.uebrige->kennung.empty())
                    k.bausteine.push_back(u.uebrige->kennung);
            }
            kante(von, it->second, zeilen, z.feld, false, false);
        }
    }

    void baue()
    {
        // Einstieg
        Planknoten s;
        if (a.planung) {
            s.id = "planung";
            s.art = Planknotenart::Planung;
            s.titel = tx.t("Rundenplanung");
            s.zeilen.push_back(tx.f("Baustein: %1", {bezugText(tx, a.planung)}));
            if (!a.planung->kennung.empty())
                s.bausteine.push_back(a.planung->kennung);
            if (a.wertungswahl) {
                s.zeilen.push_back(tx.f("Wertung je Runde: %1", {bezugText(tx, a.wertungswahl)}));
                if (!a.wertungswahl->kennung.empty())
                    s.bausteine.push_back(a.wertungswahl->kennung);
            }
        } else {
            s.id = "beginn";
            s.art = Planknotenart::Beginn;
            s.titel = tx.t("Beginn");
            s.zeilen.push_back(tx.t("alle Paare des Turniers"));
        }
        const int start = neuerKnoten(std::move(s));
        std::map<std::size_t, int> startEntscheidungen;
        for (std::size_t i = 0; i < a.start.size(); ++i)
            for (const Ziel &z : a.start[i].ziele)
                if (z.ziel == kZielEntscheidung)
                    startEntscheidungen[i] = entscheidungsKnoten(z, {}, i);
        // Phasen mit ihren Entscheidungen direkt dahinter
        std::vector<std::map<std::size_t, int>> phasenEntscheidungen(a.phasen.size());
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            const Phase &ph = a.phasen[i];
            phasenknoten[ph.id] = neuerKnoten(phasenKnoten(ph));
            for (std::size_t u = 0; u < ph.weiter.size(); ++u)
                for (const Ziel &z : ph.weiter[u].ziele)
                    if (z.ziel == kZielEntscheidung)
                        phasenEntscheidungen[i][u] = entscheidungsKnoten(z, ph.id, u);
        }
        Planknoten e;
        e.id = "ende";
        e.art = Planknotenart::Ende;
        e.titel = tx.t("Ende");
        e.zeilen.push_back(tx.t("Gesamtergebnis"));
        const int ende = neuerKnoten(std::move(e));

        // Kanten: Einstieg
        const std::string planungsbaustein = a.planung ? a.planung->kennung : std::string();
        for (std::size_t i = 0; i < a.start.size(); ++i)
            uebergang(start, a.start[i], planungsbaustein, {}, i, startEntscheidungen);
        // Einstiege der Rundentabelle (Starterbereiche je Ziel zusammengefasst)
        std::vector<std::pair<int, std::vector<std::string>>> einstiege;
        for (std::size_t r = 0; r < a.planungsfolgen.size(); ++r) {
            const auto &folge = a.planungsfolgen[r];
            const auto it = folge.empty() ? phasenknoten.end() : phasenknoten.find(folge.front());
            if (it == phasenknoten.end())
                continue;
            std::string bereich;
            if (r < a.planungsbereiche.size()) {
                const auto [von, bis] = a.planungsbereiche[r];
                bereich = bis == 0     ? tx.f("ab %1 Paare", {std::to_string(von)})
                          : von == bis ? tx.paare(von)
                                       : tx.f("%1–%2 Paare", {std::to_string(von), std::to_string(bis)});
            }
            auto einstieg = std::find_if(einstiege.begin(), einstiege.end(), [&](const auto &x) { return x.first == it->second; });
            if (einstieg == einstiege.end()) {
                einstiege.push_back({it->second, {}});
                einstieg = einstiege.end() - 1;
            }
            if (!bereich.empty())
                einstieg->second.push_back(bereich);
        }
        for (const auto &[ziel, bereiche] : einstiege)
            kante(start, ziel, bereiche.empty() ? std::vector<std::string>{} : std::vector<std::string>{verbinde(bereiche, ", ")},
                  "alle", false, true);
        if (a.start.empty() && a.planungsfolgen.empty() && !a.phasen.empty())
            kante(start, phasenknoten[a.phasen.front().id], {tx.f("Feld: %1", {feldText(tx, "alle")})}, "alle", false,
                  false);
        // Kanten: Phasen
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            const Phase &ph = a.phasen[i];
            const int von = phasenknoten[ph.id];
            const std::string baustein = ph.auswahl ? ph.auswahl->kennung : std::string();
            for (std::size_t u = 0; u < ph.weiter.size(); ++u)
                uebergang(von, ph.weiter[u], baustein, ph.id, u, phasenEntscheidungen[i]);
            if (const auto h = phasenknoten.find(ph.hoffnungsrunde); !ph.hoffnungsrunde.empty() && h != phasenknoten.end())
                kante(von, h->second, {tx.t("nach Wahl"), tx.f("Feld: %1", {feldText(tx, "uebrige")})}, "uebrige", true, false);
            if (const auto f = phasenknoten.find(ph.finalaufteilung.kleinesFinale); ph.finalaufteilung.vorgesehen() && f != phasenknoten.end())
                kante(von, f->second, {tx.t("nach Wahl"), tx.f("Feld: %1", {feldText(tx, "uebrige")})}, "uebrige", true, false);
            if (ph.typ == Phasentyp::Platzierung)
                kante(von, ende, {}, {}, false, false);
        }
        // Folgeglieder der Rundentabelle (nach `weiter`, damit dessen Bedingung zuerst steht)
        std::vector<std::pair<std::pair<int, int>, std::vector<int>>> folgen;
        for (std::size_t r = 0; r < a.planungsfolgen.size(); ++r) {
            const auto &folge = a.planungsfolgen[r];
            for (std::size_t k = 1; k < folge.size(); ++k) {
                const auto x = phasenknoten.find(folge[k - 1]), y = phasenknoten.find(folge[k]);
                if (x == phasenknoten.end() || y == phasenknoten.end())
                    continue;
                const std::pair<int, int> paar{x->second, y->second};
                auto f = std::find_if(folgen.begin(), folgen.end(), [&](const auto &z) { return z.first == paar; });
                if (f == folgen.end()) {
                    folgen.push_back({paar, {}});
                    f = folgen.end() - 1;
                }
                const int g = r < a.planungsstarter.size() && k < a.planungsstarter[r].size() ? a.planungsstarter[r][k] : 0;
                if (g > 0 && std::find(f->second.begin(), f->second.end(), g) == f->second.end())
                    f->second.push_back(g);
            }
        }
        for (const auto &[paar, groessen] : folgen) {
            std::vector<std::string> zahlen;
            for (int g : groessen)
                zahlen.push_back(std::to_string(g));
            std::vector<std::string> zeilen;
            if (groessen.size() == 1)
                zeilen.push_back(tx.f("Rundentabelle: %1", {tx.paare(groessen.front())}));
            else if (!groessen.empty())
                zeilen.push_back(tx.f("Rundentabelle: %1 Paare", {verbinde(zahlen, tx.t(" bzw. "))}));
            kante(paar.first, paar.second, zeilen, {}, false, true, false);
        }
        zusatz();
        legende();
    }

    void zusatz()
    {
        std::vector<std::string> plaetze;
        for (const Phase &ph : a.phasen) {
            if (ph.typ != Phasentyp::Platzierung)
                continue;
            if (!ph.anschliessendAn.empty())
                plaetze.push_back(tx.f("%1 anschließend an %2", {name(ph.id), name(ph.anschliessendAn)}));
            else
                plaetze.push_back(tx.f("%1 ab Platz %2", {name(ph.id), std::to_string(std::max(1, ph.plaetzeAb))}));
        }
        if (!plaetze.empty())
            p.zusatz.push_back(tx.f("Platzbereiche: %1", {verbinde(plaetze, "; ")}));
        for (const Stichrundenregel &s : a.stichrunde) {
            std::string z = s.zweck == "platzEins"       ? tx.f("Stichrunde um Platz 1: %1", {bezugText(tx, s.baustein)})
                            : s.zweck == "meisterschaft" ? tx.f("Stichrunde Meisterschaft: %1", {bezugText(tx, s.baustein)})
                            : s.zweck == "relegation"    ? tx.f("Platzierungsrunde zur Relegation: %1", {bezugText(tx, s.baustein)})
                            : s.zweck == "qualifikation" ? tx.f("Stich- oder Platzierungsrunde zur Qualifikation: %1", {bezugText(tx, s.baustein)})
                            : s.platzVon > 0             ? tx.f("Stichrunde um die Plätze %1–%2: %3",
                                                                {std::to_string(s.platzVon), std::to_string(s.platzBis),
                                                                 bezugText(tx, s.baustein)})
                                                         : tx.f("Stichrunde: %1", {bezugText(tx, s.baustein)});
            if (!s.turnierformen.empty())
                z += " " + tx.f("(Turnierform %1)", {verbinde(s.turnierformen, ", ")});
            if (!s.baustein.durch.empty())
                z += " " + tx.f("(zuständig: %1)", {durchText(tx, s.baustein.durch)});
            p.zusatz.push_back(z);
        }
        if (a.stichrunde.empty())
            p.zusatz.push_back(tx.t("Keine Stichrunde vorgesehen"));
        for (const Pflichtschritt &s : a.pflichtschritte) {
            const std::string vor = s.vor == "ersteRunde" ? tx.t("der ersten Runde") : name(s.vor);
            const std::string fehlen = s.fehlen == "disqualifikation" ? tx.t("Disqualifikation")
                                       : s.fehlen == "hinweis"        ? tx.t("Hinweis")
                                                                      : s.fehlen;
            p.zusatz.push_back(tx.f("Pflichtschritt %1 vor %2; fehlt er: %3", {q(s.id), vor, fehlen}));
        }
        for (const OffenerPunkt &o : a.offenePunkte)
            p.zusatz.push_back(tx.f("Offen: %1", {q(o.feld)}));
        if (a.offen)
            p.zusatz.push_back(tx.t("Der Ablauf trägt den Status offen"));
    }

    void legende()
    {
        bool sichtung = false, entscheidung = false, gestrichelt = false, wiederholbar = false, planung = false;
        for (const Planknoten &k : p.knoten) {
            sichtung = sichtung || (k.art == Planknotenart::Phase && k.typ == Phasentyp::Sichtung);
            entscheidung = entscheidung || k.art == Planknotenart::Entscheidung;
            wiederholbar = wiederholbar || k.wiederholbar;
        }
        for (const Plankante &k : p.kanten) {
            gestrichelt = gestrichelt || k.entscheidung;
            planung = planung || k.planung;
        }
        p.legende.push_back({"auswahl", tx.t("Auswahlrunde")});
        p.legende.push_back({"platzierung", tx.t("Platzierungsrunde")});
        if (sichtung)
            p.legende.push_back({"sichtung", tx.t("Sichtungsrunde")});
        if (entscheidung)
            p.legende.push_back({"entscheidung", tx.t("Entscheidung der Turnierleitung")});
        if (gestrichelt)
            p.legende.push_back({"kante-entscheidung", tx.t("gestrichelt: nach Wahl der Turnierleitung")});
        if (planung)
            p.legende.push_back({"planung", tx.t("grau: Weg nach der Rundentabelle")});
        if (wiederholbar)
            p.legende.push_back({"wiederholbar", tx.t("Runde kann sich wiederholen")});
    }
};

// --- Layout ------------------------------------------------------------------

constexpr double kKastenAbstand = 10;   // waagerecht zwischen Kästen
constexpr double kEbenenAbstand = 24;   // senkrecht zwischen Ebenen (Platz für Beschriftungen)
constexpr double kSpurBreite = 4;
constexpr std::size_t kTitelZeichen = 30;
constexpr std::size_t kZeilenZeichen = 44;
constexpr std::size_t kBeschriftungZeichen = 34;
constexpr double kBeschriftungZeile = 2.9;  // mm je Zeile der Kantenbeschriftung
constexpr double kBeschriftungZeichenBreite = 1.3;

// `anker`: Knotenindex → Index der Bezugsphase (Platzierung mit anschliessendAn).
void ordneAn(Ablaufplan &p, const std::map<int, int> &anker)
{
    // Umbruch der Texte (fest nach Zeichenzahl)
    for (Planknoten &k : p.knoten) {
        std::vector<std::string> z;
        for (const auto &zeile : k.zeilen)
            for (auto &teil : umbrechen(zeile, kZeilenZeichen))
                z.push_back(teil);
        k.zeilen = z;
    }
    for (Plankante &k : p.kanten) {
        std::vector<std::string> z;
        for (const auto &zeile : k.beschriftung)
            for (auto &teil : umbrechen(zeile, kBeschriftungZeichen))
                z.push_back(teil);
        k.beschriftung = z;
        std::size_t laengste = 0;
        for (const auto &zeile : k.beschriftung)
            laengste = std::max(laengste, zeichen(zeile));
        k.beschriftungsbreite = k.beschriftung.empty() ? 0 : static_cast<double>(laengste) * kBeschriftungZeichenBreite + 2;
        k.beschriftungshoehe = k.beschriftung.empty() ? 0 : static_cast<double>(k.beschriftung.size()) * kBeschriftungZeile + 1.2;
    }

    const int n = static_cast<int>(p.knoten.size());
    std::vector<std::vector<int>> aus(static_cast<std::size_t>(n));
    for (std::size_t i = 0; i < p.kanten.size(); ++i)
        aus[static_cast<std::size_t>(p.kanten[i].von)].push_back(static_cast<int>(i));
    // Rückläufe (Kanten zu einem Knoten auf dem Suchweg) erkennen, in Knotenreihenfolge.
    std::vector<int> farbe(static_cast<std::size_t>(n), 0);
    std::function<void(int)> besuche = [&](int x) {
        farbe[static_cast<std::size_t>(x)] = 1;
        for (int ki : aus[static_cast<std::size_t>(x)]) {
            Plankante &k = p.kanten[static_cast<std::size_t>(ki)];
            if (farbe[static_cast<std::size_t>(k.nach)] == 1)
                k.ruecklauf = true;
            else if (farbe[static_cast<std::size_t>(k.nach)] == 0)
                besuche(k.nach);
        }
        farbe[static_cast<std::size_t>(x)] = 2;
    };
    for (int i = 0; i < n; ++i)
        if (farbe[static_cast<std::size_t>(i)] == 0)
            besuche(i);
    // Längster Pfad (Kahn, stets der kleinste freie Index zuerst).
    std::vector<int> ebene(static_cast<std::size_t>(n), 0), eingang(static_cast<std::size_t>(n), 0);
    for (const Plankante &k : p.kanten)
        if (!k.ruecklauf)
            ++eingang[static_cast<std::size_t>(k.nach)];
    std::set<int> frei;
    for (int i = 0; i < n; ++i)
        if (eingang[static_cast<std::size_t>(i)] == 0)
            frei.insert(i);
    while (!frei.empty()) {
        const int x = *frei.begin();
        frei.erase(frei.begin());
        for (int ki : aus[static_cast<std::size_t>(x)]) {
            const Plankante &k = p.kanten[static_cast<std::size_t>(ki)];
            if (k.ruecklauf)
                continue;
            ebene[static_cast<std::size_t>(k.nach)] =
                std::max(ebene[static_cast<std::size_t>(k.nach)], ebene[static_cast<std::size_t>(x)] + 1);
            if (--eingang[static_cast<std::size_t>(k.nach)] == 0)
                frei.insert(k.nach);
        }
    }
    // Das Ende steht immer allein ganz unten.
    int tiefste = 0;
    for (int i = 0; i < n; ++i)
        if (p.knoten[static_cast<std::size_t>(i)].art != Planknotenart::Ende)
            tiefste = std::max(tiefste, ebene[static_cast<std::size_t>(i)]);
    for (int i = 0; i < n; ++i)
        if (p.knoten[static_cast<std::size_t>(i)].art == Planknotenart::Ende)
            ebene[static_cast<std::size_t>(i)] = tiefste + 1;
    for (int i = 0; i < n; ++i)
        p.knoten[static_cast<std::size_t>(i)].ebene = ebene[static_cast<std::size_t>(i)];

    // Spurpunkte für Kanten über mehrere Ebenen
    for (std::size_t ki = 0; ki < p.kanten.size(); ++ki) {
        Plankante &k = p.kanten[ki];
        if (k.ruecklauf)
            continue;
        const int von = p.knoten[static_cast<std::size_t>(k.von)].ebene, nach = p.knoten[static_cast<std::size_t>(k.nach)].ebene;
        for (int l = von + 1; l < nach; ++l) {
            Planknoten s;
            s.id = "spur:" + std::to_string(ki) + ":" + std::to_string(l);
            s.art = Planknotenart::Spur;
            s.ebene = l;
            s.breite = kSpurBreite;
            p.knoten.push_back(s);
            k.spur.push_back(static_cast<int>(p.knoten.size()) - 1);
        }
    }
    const int alle = static_cast<int>(p.knoten.size());
    int ebenen = 0;
    for (const Planknoten &k : p.knoten)
        ebenen = std::max(ebenen, k.ebene + 1);
    p.ebenen = ebenen;
    // Nachbarn zwischen benachbarten Ebenen (Kette über die Spurpunkte)
    std::vector<std::vector<int>> vor(static_cast<std::size_t>(alle)), nach(static_cast<std::size_t>(alle));
    for (const Plankante &k : p.kanten) {
        if (k.ruecklauf)
            continue;
        std::vector<int> kette{k.von};
        kette.insert(kette.end(), k.spur.begin(), k.spur.end());
        kette.push_back(k.nach);
        for (std::size_t i = 1; i < kette.size(); ++i) {
            nach[static_cast<std::size_t>(kette[i - 1])].push_back(kette[i]);
            vor[static_cast<std::size_t>(kette[i])].push_back(kette[i - 1]);
        }
    }
    std::vector<std::vector<int>> reihen(static_cast<std::size_t>(ebenen));
    for (int i = 0; i < alle; ++i)
        reihen[static_cast<std::size_t>(p.knoten[static_cast<std::size_t>(i)].ebene)].push_back(i);
    std::vector<double> lage(static_cast<std::size_t>(alle), 0);
    auto merkeLage = [&](int l) {
        const auto &r = reihen[static_cast<std::size_t>(l)];
        for (std::size_t i = 0; i < r.size(); ++i)
            lage[static_cast<std::size_t>(r[i])] = static_cast<double>(i);
    };
    // Spurpunkte zunächst an der Stelle ihrer Quelle einsortieren.
    for (int l = 0; l < ebenen; ++l)
        merkeLage(l);
    auto sortiere = [&](int l, const std::vector<std::vector<int>> &bezug) {
        auto &r = reihen[static_cast<std::size_t>(l)];
        std::vector<std::pair<double, int>> schluessel;
        for (std::size_t i = 0; i < r.size(); ++i) {
            const auto &b = bezug[static_cast<std::size_t>(r[i])];
            double s = lage[static_cast<std::size_t>(r[i])];
            if (!b.empty()) {
                double summe = 0;
                for (int x : b)
                    summe += lage[static_cast<std::size_t>(x)];
                s = summe / static_cast<double>(b.size());
            }
            schluessel.emplace_back(s, r[i]);
        }
        std::stable_sort(schluessel.begin(), schluessel.end(),
                         [](const auto &x, const auto &y) { return x.first < y.first - 1e-9; });
        for (std::size_t i = 0; i < r.size(); ++i)
            r[i] = schluessel[i].second;
        merkeLage(l);
    };
    for (int durchgang = 0; durchgang < 4; ++durchgang) {
        for (int l = 1; l < ebenen; ++l)
            sortiere(l, vor);
        for (int l = ebenen - 2; l >= 0; --l)
            sortiere(l, nach);
    }
    for (int l = 1; l < ebenen; ++l)
        sortiere(l, vor);
    // anschliessendAn: direkt rechts neben die Bezugsphase derselben Ebene.
    for (const auto &[knoten, bezug] : anker) {
        auto &r = reihen[static_cast<std::size_t>(p.knoten[static_cast<std::size_t>(knoten)].ebene)];
        if (p.knoten[static_cast<std::size_t>(bezug)].ebene != p.knoten[static_cast<std::size_t>(knoten)].ebene)
            continue;
        r.erase(std::find(r.begin(), r.end(), knoten));
        r.insert(std::find(r.begin(), r.end(), bezug) + 1, knoten);
    }

    // Größen (der Titel bekommt seinen Umbruch als Zeilenwechsel)
    for (Planknoten &k : p.knoten) {
        if (k.art == Planknotenart::Spur)
            continue;
        std::vector<std::string> titel = umbrechen(k.titel, kTitelZeichen);
        k.titel = verbinde(titel, "\n");
        // Markierung „wiederholbar“: neben dem Kreispfeil etwas schmaler umbrechen.
        // Zu lang: vor der Klammer („(ab 49 Paaren 3 …)“) umbrechen, danach je Teil.
        std::vector<std::string> wiederholung;
        {
            const std::size_t klammer = k.wiederholung.find(" (");
            const bool teilen = zeichen(k.wiederholung) > kZeilenZeichen - 6 && klammer != std::string::npos;
            for (const auto &teil : teilen ? std::vector<std::string>{k.wiederholung.substr(0, klammer),
                                                                      k.wiederholung.substr(klammer + 1)}
                                           : std::vector<std::string>{k.wiederholung})
                for (auto &z : umbrechen(teil, kZeilenZeichen - 6))
                    wiederholung.push_back(z);
        }
        if (k.wiederholbar)
            k.wiederholung = verbinde(wiederholung, "\n");
        k.breite = kPlanKastenBreite;
        k.hoehe = 3 + static_cast<double>(titel.size()) * kPlanTitelHoehe
                  + static_cast<double>(k.zeilen.size()) * kPlanZeilenHoehe
                  + (k.wiederholbar ? static_cast<double>(std::max<std::size_t>(1, wiederholung.size())) * kPlanZeilenHoehe + 1 : 0)
                  + 2.5;
    }
    std::vector<double> reihenHoehe(static_cast<std::size_t>(ebenen), 12), reihenBreite(static_cast<std::size_t>(ebenen), 0);
    for (int l = 0; l < ebenen; ++l) {
        const auto &r = reihen[static_cast<std::size_t>(l)];
        for (std::size_t i = 0; i < r.size(); ++i) {
            const Planknoten &k = p.knoten[static_cast<std::size_t>(r[i])];
            reihenHoehe[static_cast<std::size_t>(l)] = std::max(reihenHoehe[static_cast<std::size_t>(l)], k.hoehe);
            reihenBreite[static_cast<std::size_t>(l)] += k.breite + (i ? kKastenAbstand : 0);
        }
    }
    double breite = 0;
    for (double b : reihenBreite)
        breite = std::max(breite, b);
    breite += 2 * kPlanRand;
    // Zwischenraum unter jeder Ebene: Platz für zwei Stufen der höchsten Beschriftung.
    std::vector<double> hoechsteBeschriftung(static_cast<std::size_t>(ebenen), 0), abstand(static_cast<std::size_t>(ebenen), kEbenenAbstand);
    for (const Plankante &k : p.kanten)
        if (!k.ruecklauf) {
            auto &h = hoechsteBeschriftung[static_cast<std::size_t>(p.knoten[static_cast<std::size_t>(k.von)].ebene)];
            h = std::max(h, k.beschriftungshoehe);
        }
    for (int l = 0; l < ebenen; ++l)
        abstand[static_cast<std::size_t>(l)] = std::max(kEbenenAbstand, 2 * hoechsteBeschriftung[static_cast<std::size_t>(l)] + 7);
    double y = kPlanRand;
    std::vector<double> reihenOben(static_cast<std::size_t>(ebenen), 0);
    for (int l = 0; l < ebenen; ++l) {
        reihenOben[static_cast<std::size_t>(l)] = y;
        const auto &r = reihen[static_cast<std::size_t>(l)];
        double x = (breite - reihenBreite[static_cast<std::size_t>(l)]) / 2;
        for (std::size_t i = 0; i < r.size(); ++i) {
            Planknoten &k = p.knoten[static_cast<std::size_t>(r[i])];
            k.spalte = static_cast<int>(i);
            k.x = x;
            k.y = y;
            if (k.art == Planknotenart::Spur)
                k.hoehe = reihenHoehe[static_cast<std::size_t>(l)];
            x += k.breite + kKastenAbstand;
        }
        y += reihenHoehe[static_cast<std::size_t>(l)] + abstand[static_cast<std::size_t>(l)];
    }
    double hoehe = y - abstand[static_cast<std::size_t>(ebenen - 1)] + kPlanRand;

    // Wege: Ausgänge unten, Eingänge oben, je Knoten nach der Lage der Gegenseite verteilt.
    auto mitte = [&](int i) {
        const Planknoten &k = p.knoten[static_cast<std::size_t>(i)];
        return k.x + k.breite / 2;
    };
    std::map<int, std::vector<std::pair<double, int>>> ausgaenge, eingaenge;
    for (std::size_t ki = 0; ki < p.kanten.size(); ++ki) {
        const Plankante &k = p.kanten[ki];
        if (k.ruecklauf)
            continue;
        const int erst = k.spur.empty() ? k.nach : k.spur.front();
        const int letzt = k.spur.empty() ? k.von : k.spur.back();
        ausgaenge[k.von].emplace_back(mitte(erst), static_cast<int>(ki));
        eingaenge[k.nach].emplace_back(mitte(letzt), static_cast<int>(ki));
    }
    std::map<int, double> ausX, einX;
    auto verteile = [&](std::map<int, std::vector<std::pair<double, int>>> &m, std::map<int, double> &ziel) {
        for (auto &[knoten, l] : m) {
            std::stable_sort(l.begin(), l.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
            const Planknoten &k = p.knoten[static_cast<std::size_t>(knoten)];
            const double nutz = k.breite * 0.8;
            for (std::size_t i = 0; i < l.size(); ++i)
                ziel[l[i].second] = k.x + k.breite * 0.1 + nutz * (static_cast<double>(i) + 1) / (static_cast<double>(l.size()) + 1);
        }
    };
    verteile(ausgaenge, ausX);
    verteile(eingaenge, einX);
    int rueck = 0;
    for (std::size_t ki = 0; ki < p.kanten.size(); ++ki) {
        Plankante &k = p.kanten[ki];
        const Planknoten &a = p.knoten[static_cast<std::size_t>(k.von)];
        const Planknoten &b = p.knoten[static_cast<std::size_t>(k.nach)];
        k.weg.clear();
        if (k.ruecklauf) {
            const double rx = breite - kPlanRand / 2 + 3.0 * rueck++;
            k.weg = {{a.x + a.breite, a.y + a.hoehe / 2}, {rx, a.y + a.hoehe / 2}, {rx, b.y + b.hoehe / 2},
                     {b.x + b.breite, b.y + b.hoehe / 2}};
            continue;
        }
        k.weg.push_back({ausX[static_cast<int>(ki)], a.y + a.hoehe});
        for (int s : k.spur) {
            const Planknoten &sp = p.knoten[static_cast<std::size_t>(s)];
            k.weg.push_back({sp.x + sp.breite / 2, sp.y});
            k.weg.push_back({sp.x + sp.breite / 2, sp.y + sp.hoehe});
        }
        k.weg.push_back({einX[static_cast<int>(ki)], b.y});
    }
    if (rueck > 0)
        breite += 3.0 * rueck + kPlanRand;

    // Beschriftungen: auf dem ersten Abschnitt im Zwischenraum unter der Quelle,
    // zwei Höhenstufen, damit sich benachbarte nicht überdecken.
    std::map<int, std::vector<int>> jeEbene;
    for (std::size_t ki = 0; ki < p.kanten.size(); ++ki) {
        Plankante &k = p.kanten[ki];
        if (k.beschriftung.empty())
            continue;
        if (k.ruecklauf) {
            k.beschriftungsmitte = {k.weg[1].x, (k.weg[1].y + k.weg[2].y) / 2};
            continue;
        }
        jeEbene[p.knoten[static_cast<std::size_t>(k.von)].ebene].push_back(static_cast<int>(ki));
    }
    for (auto &[l, liste] : jeEbene) {
        const double oben = reihenOben[static_cast<std::size_t>(l)] + reihenHoehe[static_cast<std::size_t>(l)];
        const double h = hoechsteBeschriftung[static_cast<std::size_t>(l)];
        const double stufen[2] = {oben + 2.5 + h / 2, oben + 4.5 + h * 1.5};
        auto xBei = [&](const Plankante &k, double yy) {
            const Planpunkt a = k.weg[0], b = k.weg[1];
            if (std::abs(b.y - a.y) < 1e-6)
                return (a.x + b.x) / 2;
            const double t = std::clamp((yy - a.y) / (b.y - a.y), 0.0, 1.0);
            return a.x + (b.x - a.x) * t;
        };
        std::stable_sort(liste.begin(), liste.end(), [&](int x, int y2) {
            return xBei(p.kanten[static_cast<std::size_t>(x)], stufen[0]) < xBei(p.kanten[static_cast<std::size_t>(y2)], stufen[0]);
        });
        std::vector<std::pair<double, double>> belegt[2]; // je Stufe: [links, rechts]
        for (int ki : liste) {
            Plankante &k = p.kanten[static_cast<std::size_t>(ki)];
            const double w = k.beschriftungsbreite;
            bool gesetzt = false;
            for (int s = 0; s < 2 && !gesetzt; ++s) {
                const double x = xBei(k, stufen[s]);
                bool passt = true;
                for (const auto &[li, re] : belegt[s])
                    passt = passt && (x + w / 2 + 1 < li || x - w / 2 - 1 > re);
                if (passt) {
                    k.beschriftungsmitte = {x, stufen[s]};
                    belegt[s].emplace_back(x - w / 2, x + w / 2);
                    gesetzt = true;
                }
            }
            if (!gesetzt) {
                // rechts neben die letzte der unteren Stufe schieben
                double x = xBei(k, stufen[1]);
                for (const auto &[li, re] : belegt[1])
                    if (x - w / 2 - 1 <= re && x + w / 2 + 1 >= li)
                        x = re + w / 2 + 1.5;
                k.beschriftungsmitte = {x, stufen[1]};
                belegt[1].emplace_back(x - w / 2, x + w / 2);
            }
            breite = std::max(breite, k.beschriftungsmitte.x + w / 2 + 2);
        }
    }
    p.breite = breite;
    p.hoehe = hoehe;
}

std::shared_ptr<const Ablaufdaten> datenVon(const Regelwerk &r)
{
    if (r.ablaeufe.ablaeufe.empty())
        return std::make_shared<const Ablaufdaten>(impliziteAblaufdaten(r));
    return std::shared_ptr<const Ablaufdaten>(&r.ablaeufe, [](const Ablaufdaten *) {});
}

// Gleiche Gründe (z. B. je Phase wiederholt) nur einmal, Reihenfolge bleibt.
void ohneDoppel(std::vector<std::string> &l)
{
    std::vector<std::string> neu;
    for (auto &x : l)
        if (std::find(neu.begin(), neu.end(), x) == neu.end())
            neu.push_back(x);
    l = std::move(neu);
}

void setzeKopf(Ablaufplan &p, const Planoptionen &o)
{
    const Texte tx(o);
    p.titel = tx.t("Ablaufplan");
    std::vector<std::string> teile;
    if (!p.art.empty())
        teile.push_back(tx.f("Wettbewerbsart %1", {p.art}));
    teile.push_back(tx.f("Ablauf %1", {p.ablauf}));
    if (!p.turnierformen.empty())
        teile.push_back(tx.f("Turnierform %1", {verbinde(p.turnierformen, ", ")}));
    if (!p.startgruppen.empty())
        teile.push_back(tx.f("Startgruppe %1", {verbinde(p.startgruppen, ", ")}));
    if (p.implizit)
        teile.push_back(tx.t("aus den Regeln der Fassung abgeleitet"));
    p.kopf = verbinde(teile, " · ");
    p.sperrtitel = tx.t("Gesperrt: nach diesem Ablauf kann kein Turnier beginnen");
}

} // namespace

Ablaufplan baueAblaufplan(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk *regeln, const Planoptionen &o)
{
    Bau b{d, a, regeln, Texte(o), {}, {}};
    b.p.ablauf = a.name;
    b.p.implizit = d.implizit;
    b.baue();
    std::map<int, int> anker;
    for (const Phase &ph : a.phasen)
        if (!ph.anschliessendAn.empty())
            if (const auto x = b.phasenknoten.find(ph.id), y = b.phasenknoten.find(ph.anschliessendAn);
                x != b.phasenknoten.end() && y != b.phasenknoten.end())
                anker[x->second] = y->second;
    ordneAn(b.p, anker);
    setzeKopf(b.p, o);
    return std::move(b.p);
}

namespace {
std::string rundentypName(const std::string &typ)
{
    return typ == "viertelfinale" ? "Viertelfinale" : typ == "halbfinale" ? "Halbfinale" : "Endrunde";
}
} // namespace

// Turnierformen, die es nur für zusätzliche Startgruppen wie diese gibt (SQ und SA für Senioren Gold und Diamond).
static std::vector<std::string> cupformen(const Wettbewerbsart &w, const std::string &gruppe)
{
    std::vector<std::string> l;
    for (const Turnierform &f : w.turnierformen) {
        const bool nurZusatz = !f.klassen.empty() && std::all_of(f.klassen.begin(), f.klassen.end(), [&](const Formklassen &k) {
            return !k.startgruppen.empty() && std::all_of(k.startgruppen.begin(), k.startgruppen.end(), [&](const std::string &g) { return w.istZusatzgruppe(g); });
        });
        if (nurZusatz && std::any_of(f.klassen.begin(), f.klassen.end(), [&](const Formklassen &k) {
                return std::find(k.startgruppen.begin(), k.startgruppen.end(), gruppe) != k.startgruppen.end();
            }))
            l.push_back(f.kuerzel);
    }
    return l;
}

std::vector<Ablaufvariante> ablaufvarianten(const Regelwerk &r)
{
    const auto d = datenVon(r);
    std::vector<Ablaufvariante> v;
    for (const Artablauf &art : d->arten) {
        std::vector<Ablaufvariante> eigene;
        auto eintrag = [&](const std::string &ablauf) -> Ablaufvariante & {
            for (auto &x : eigene)
                if (x.ablauf == ablauf)
                    return x;
            eigene.push_back({art.art, ablauf, {}, {}, false});
            return eigene.back();
        };
        if (!art.ablauf.empty())
            eintrag(art.ablauf);
        for (const auto &[form, ablauf] : art.ablaufJeForm)
            if (ablauf != art.ablauf)
                eintrag(ablauf).turnierformen.push_back(form);
        const Wettbewerbsart *w = r.wettbewerbsart(art.art);
        std::vector<Ablaufvariante> cups; // Cups mit dem gewöhnlichen Ablauf der Art
        if (w && !art.ablauf.empty())
            for (const std::string &gruppe : w->zusatzgruppen)
                if (auto formen = cupformen(*w, gruppe); !formen.empty()
                    && std::none_of(art.ablaufJeStartgruppe.begin(), art.ablaufJeStartgruppe.end(), [&](const Gruppenablauf &g) { return g.startgruppe == gruppe; }))
                    cups.push_back({art.art, art.ablauf, std::move(formen), {gruppe}, true});
        for (const Gruppenablauf &g : art.ablaufJeStartgruppe) {
            Ablaufvariante &x = eintrag(g.ablauf);
            x.startgruppen.push_back(g.startgruppe);
            for (const auto &f : g.turnierformen)
                if (std::find(x.turnierformen.begin(), x.turnierformen.end(), f) == x.turnierformen.end())
                    x.turnierformen.push_back(f);
            x.cup = w && !cupformen(*w, g.startgruppe).empty();
        }
        if (!eigene.empty()) // gleich hinter dem gewöhnlichen Ablauf
            eigene.insert(eigene.begin() + 1, cups.begin(), cups.end());
        v.insert(v.end(), eigene.begin(), eigene.end());
    }
    return v;
}

std::vector<Ablaufuebersicht> ablaufuebersicht(const Regelwerk &r)
{
    const auto d = datenVon(r);
    std::vector<Ablaufuebersicht> l;
    for (const Ablaufvariante &v : ablaufvarianten(r)) {
        Ablaufuebersicht x;
        x.variante = v;
        x.gesperrt = !ablaufplanDerArt(r, v.art, v.ablauf, {}).sperrgruende.empty();
        if (const Ablaufdefinition *a = d->ablaufdefinition(v.ablauf)) {
            if (const AjsGeltung *g = ajsGeltungDesAblaufs(*d, *a, r)) {
                const AjsRegeln &ajs = r.regeln.ajs;
                x.ajsAb = rundentypName(g->runden.front());
                x.ajsStartgruppen = ajs.startgruppen;
                x.ajsSolotaenze = static_cast<int>(std::count(ajs.finaleTanzfolge.begin(), ajs.finaleTanzfolge.end(), "solo"));
            }
            auto name = [&](const std::string &id) {
                const Phase *p = a->phase(id);
                return p && !p->name.empty() ? p->name : id;
            };
            for (const Phase &p : a->phasen) {
                Uebersichtsrunde u;
                u.id = p.id;
                u.name = name(p.id);
                u.typ = p.typ;
                u.wiederholbar = p.wiederholbar;
                for (const Phase *w : phasenvarianten(p))
                    if (const Wertungsschema *s = d->wertung(w->wertung))
                        u.wertungen.push_back({s->name, s->erfassung, s->auswertung ? s->auswertung->kennung : std::string()});
                for (const Uebergang &w : p.weiter)
                    for (const Ziel &z : w.ziele) {
                        const bool entscheidung = z.ziel == kZielEntscheidung;
                        std::vector<std::string> ziele;
                        for (const auto &o : entscheidung ? z.optionen : std::vector<std::string>{z.ziel})
                            ziele.push_back(name(o));
                        const std::string durch = entscheidung ? z.durch : std::string();
                        // Gleiche Bedingung der Wertung und Zuständigkeit: eine Zeile, jedes Ziel einmal.
                        const auto it = std::find_if(u.danach.begin(), u.danach.end(), [&](const Uebersichtsfolge &f) {
                            return f.wertungen == w.wenn.wertungen && f.durch == durch && f.ziele.empty() == ziele.empty();
                        });
                        Uebersichtsfolge &f = it != u.danach.end() ? *it : u.danach.emplace_back(Uebersichtsfolge{w.wenn.wertungen, {}, durch});
                        for (const auto &o : ziele)
                            if (std::find(f.ziele.begin(), f.ziele.end(), o) == f.ziele.end())
                                f.ziele.push_back(o);
                    }
                if (!p.hoffnungsrunde.empty()) // freiwillig eingeschoben
                    u.danach.push_back({{}, {name(p.hoffnungsrunde)}, "turnierleiter"});
                if (p.finalaufteilung.vorgesehen())
                    u.danach.push_back({{}, {name(p.finalaufteilung.kleinesFinale), name(p.finalaufteilung.grossesFinale)}, "turnierleiter"});
                x.runden.push_back(std::move(u));
            }
        }
        l.push_back(std::move(x));
    }
    return l;
}

Ablaufplan ablaufplanDerArt(const Regelwerk &r, const std::string &art, const std::string &ablaufname, Planoptionen o)
{
    const auto d = datenVon(r);
    const bool geprueft = !r.ablaeufe.ablaeufe.empty();
    const Artablauf *aa = d->art(art);
    std::string name = ablaufname;
    if (name.empty())
        name = d->implizit ? "einzel" : aa ? aa->ablauf : std::string();
    const Ablaufdefinition *a = d->ablaufdefinition(name);
    if (!a) {
        Ablaufplan p;
        p.art = art;
        p.ablauf = name;
        p.fehler = satz("Ablauf %1 gibt es im Regelwerk nicht", q(name));
        setzeKopf(p, o);
        return p;
    }
    if (o.bezeichnung.standard() && aa && !aa->bezeichnungStarter.empty()) {
        if (const Wettbewerbsart *w = r.wettbewerbsart(art))
            o.bezeichnung.fundstellenErsatz = w->fundstellenErsatz;
        o.bezeichnung.einzahl = aa->bezeichnungStarter;
        o.bezeichnung.mehrzahl = aa->bezeichnungStarterMehrzahl.empty() ? aa->bezeichnungStarter
                                                                        : aa->bezeichnungStarterMehrzahl;
        o.bezeichnung.einzahlEnglisch = aa->bezeichnungStarterEnglisch;
        o.bezeichnung.mehrzahlEnglisch = aa->bezeichnungStarterMehrzahlEnglisch;
    }
    Ablaufplan p = baueAblaufplan(*d, *a, &r.fuerWettbewerbsart(art), o);
    p.art = art;
    if (aa && aa->ablauf != name)
        for (const auto &[form, ablauf] : aa->ablaufJeForm)
            if (ablauf == name)
                p.turnierformen.push_back(form);
    if (aa)
        for (const Gruppenablauf &g : aa->ablaufJeStartgruppe)
            if (g.ablauf == name) {
                p.startgruppen.push_back(g.startgruppe);
                p.turnierformen.insert(p.turnierformen.end(), g.turnierformen.begin(), g.turnierformen.end());
            }
    // Sperrgründe wie ablaufDesTurniers (kern/engine.cpp)
    if (aa && aa->offen)
        p.sperrgruende.push_back(satz("Wettbewerbsart %1: status offen", q(aa->art)));
    if (geprueft && !a->startbar) {
        if (a->sperrgruende.empty())
            p.sperrgruende.push_back(satz("Ablauf %1 ist nicht geprüft oder nicht startbar", q(name)));
        for (const auto &s : a->sperrgruende)
            p.sperrgruende.push_back(s);
    }
    if (!d->implizit)
        for (const auto &s : nichtAusfuehrbar(*d, *a, r.fuerWettbewerbsart(art)))
            p.sperrgruende.push_back(s);
    ohneDoppel(p.sperrgruende);
    setzeKopf(p, o);
    return p;
}

Ablaufplan ablaufplanDesTurniers(const Turnier &t, const Regelwerk &r, Planoptionen o)
{
    const Ablaufbezug b = ablaufDesTurniers(t, r);
    if (o.bezeichnung.standard())
        o.bezeichnung = starterbezeichnung(t, r);
    Ablaufplan p;
    if (b.ablauf && b.daten) {
        p = baueAblaufplan(*b.daten, *b.ablauf, &r, o);
    } else {
        p.fehler = b.sperrgruende.empty() ? satz("kein Ablauf") : b.sperrgruende.front();
    }
    p.art = b.art ? b.art->art : t.wettbewerbsart;
    if (b.ablauf)
        p.ablauf = b.ablauf->name;
    if (!t.turnierform.empty() && b.art && !b.art->ablaufJeForm.empty())
        p.turnierformen = {t.turnierform};
    if (b.ablauf && b.art && b.ablauf->name != b.art->ablaufFuer(t.turnierform) && !t.startgruppe.empty())
        p.startgruppen = {t.startgruppe};
    p.sperrgruende = b.sperrgruende;
    ohneDoppel(p.sperrgruende);
    setzeKopf(p, o);
    return p;
}

std::vector<std::string> plantexte(const Ablaufplan &p, bool mitSperrgruenden)
{
    std::vector<std::string> t{p.titel, p.kopf};
    if (mitSperrgruenden) {
        if (!p.sperrgruende.empty())
            t.push_back(p.sperrtitel);
        t.insert(t.end(), p.sperrgruende.begin(), p.sperrgruende.end());
    }
    for (const Planknoten &k : p.knoten) {
        if (k.art == Planknotenart::Spur)
            continue;
        t.push_back(k.titel);
        t.insert(t.end(), k.zeilen.begin(), k.zeilen.end());
        if (!k.wiederholung.empty())
            t.push_back(k.wiederholung);
    }
    for (const Plankante &k : p.kanten)
        t.insert(t.end(), k.beschriftung.begin(), k.beschriftung.end());
    t.insert(t.end(), p.zusatz.begin(), p.zusatz.end());
    for (const auto &l : p.legende)
        t.push_back(l.text);
    return t;
}

} // namespace tz

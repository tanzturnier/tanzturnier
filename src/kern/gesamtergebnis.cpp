#include "gesamtergebnis.h"
#include "kern/satz.h"

#include "kern/fundstellen.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <limits>
#include <map>
#include <set>

namespace tz {

std::string platzText(const Platzbereich &p)
{
    if (p.ohnePlatz())
        return {};
    if (!p.geteilt())
        return std::to_string(p.von) + ".";
    return std::to_string(p.von) + ".\u2013" + std::to_string(p.bis) + ".";
}

std::vector<Platzbereich> plaetzeAusEndrunde(const std::vector<double> &endplaetze, int ersterPlatz)
{
    const std::size_t n = endplaetze.size();
    std::vector<std::size_t> ordnung(n);
    for (std::size_t i = 0; i < n; ++i)
        ordnung[i] = i;
    std::stable_sort(ordnung.begin(), ordnung.end(),
                     [&](std::size_t a, std::size_t b) { return endplaetze[a] < endplaetze[b]; });
    std::vector<Platzbereich> bereiche(n);
    for (std::size_t i = 0; i < n;) {
        std::size_t j = i;
        while (j < n && endplaetze[ordnung[j]] == endplaetze[ordnung[i]])
            ++j;
        for (std::size_t k = i; k < j; ++k)
            bereiche[ordnung[k]] = {ersterPlatz + static_cast<int>(i),
                                    ersterPlatz + static_cast<int>(j) - 1};
        i = j;
    }
    return bereiche;
}

namespace {

bool enthalten(const std::vector<int> &v, int x)
{
    return std::find(v.begin(), v.end(), x) != v.end();
}

} // namespace

int hintersterSchluessel(Rangrichtung r)
{
    return r == Rangrichtung::HoeherBesser ? -1 : std::numeric_limits<int>::max(); // auch hinter 0 Kreuzen
}

bool schluesselBesser(int a, int b, Rangrichtung r)
{
    return r == Rangrichtung::HoeherBesser ? a > b : a < b;
}

namespace {

// Wer in einer Runde endet und welche Plätze sie belegt. Das hängt nicht davon ab, bei welchem Platz ihr Block beginnt.
struct Block {
    std::vector<std::size_t> raus;   // in dieser Runde ausgeschieden bzw. platziert (ohne D)
    std::vector<std::size_t> dqHier; // in dieser Runde zuletzt getanzt, disqualifiziert
    int belegt = 0;                  // Zahl der Plätze, die die Runde vergibt
    int erster = 0;                  // erster Platz des Blocks (0 = noch offen)
    bool ohnePlatz = false;          // Platzvorgabe nicht auflösbar
};

struct Platzregeln {
    bool endrundeOhneAufruecken, dqMitPlatz, letzterBleibtLeer, alteDqPlaetze;
    bool bleibtFrei(const Rundenteilnahme &r) const
    {
        return endrundeOhneAufruecken && !dqMitPlatz && !letzterBleibtLeer && (r.endrunde || !alteDqPlaetze);
    }
};

// Schritt 1: je Runde, wer hier endet (ohne D), wer hier zuletzt getanzt hat und
// disqualifiziert ist, und wie viele Plätze die Runde belegt.
std::vector<Block> bildeBloecke(const std::vector<Rundenteilnahme> &runden, const std::set<int> &dq, const Platzregeln &regeln)
{
    std::vector<Block> bloecke(runden.size());
    for (std::size_t ri = 0; ri < runden.size(); ++ri) {
        const Rundenteilnahme &r = runden[ri];
        Block &b = bloecke[ri];
        // Weitergekommen ist, wer in IRGENDEINER späteren Runde steht
        // (Hoffnungsrunden, gesetzte Paare in Folgerunden, Nachrücker). Wer in
        // eine parallele Platzierungsphase geht, bekommt dort seinen Platz.
        std::vector<int> spaeter;
        for (std::size_t j = ri + 1; j < runden.size(); ++j)
            spaeter.insert(spaeter.end(), runden[j].startnummern.begin(), runden[j].startnummern.end());
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
            const int nr = r.startnummern[i];
            if (enthalten(spaeter, nr))
                continue;
            (dq.count(nr) ? b.dqHier : b.raus).push_back(i);
        }
        b.belegt = static_cast<int>(b.raus.size());
        if (regeln.dqMitPlatz || regeln.letzterBleibtLeer || regeln.bleibtFrei(r))
            b.belegt += static_cast<int>(b.dqHier.size()); // „bleibt Letzter“, C 19.1: Platz bleibt frei; WDSF: letzter Platz der Runde
    }
    return bloecke;
}

// Schritt 2: erster Platz je Block. Ohne Vorgabe: nach allen späteren Runden (bisher).
class Blockfolge
{
public:
    Blockfolge(const std::vector<Rundenteilnahme> &runden, std::vector<Block> &bloecke, std::vector<std::string> &hinweise)
        : m_runden(runden), m_bloecke(bloecke), m_hinweise(hinweise), m_spaeterBelegt(runden.size() + 1, 0), m_zustand(runden.size(), Offen)
    {
        for (std::size_t ri = runden.size(); ri-- > 0;)
            m_spaeterBelegt[ri] = m_spaeterBelegt[ri + 1] + bloecke[ri].belegt;
    }

    // Runden nach erstem Platz; gleich: spätere Runde zuerst (ohne Vorgaben
    // genau die bisherige Folge von der letzten Runde zur ersten).
    std::vector<int> folge()
    {
        std::vector<int> l(m_runden.size());
        for (std::size_t ri = 0; ri < l.size(); ++ri) {
            ersterPlatz(static_cast<int>(ri));
            l[ri] = static_cast<int>(ri);
        }
        std::stable_sort(l.begin(), l.end(), [&](int a, int b) {
            const int ea = block(a).erster, eb = block(b).erster;
            return ea != eb ? ea < eb : a > b;
        });
        return l;
    }

private:
    enum Zustand { Offen, InArbeit, Fertig };

    Block &block(int ri) { return m_bloecke[static_cast<std::size_t>(ri)]; }

    int ersterPlatz(int ri)
    {
        Block &b = block(ri);
        Zustand &z = m_zustand[static_cast<std::size_t>(ri)];
        if (z == Fertig)
            return b.erster;
        const Rundenteilnahme &r = m_runden[static_cast<std::size_t>(ri)];
        const int standard = 1 + m_spaeterBelegt[static_cast<std::size_t>(ri) + 1];
        if (z == InArbeit) { // Kreis über anschliessendAn
            b.ohnePlatz = true;
            return standard;
        }
        z = InArbeit;
        int erster = standard;
        if (r.plaetzeAb > 0)
            erster = r.plaetzeAb;
        else if (r.anschliessendAn >= 0)
            erster = platzNach(ri, r.anschliessendAn, standard);
        b.erster = erster;
        z = Fertig;
        return erster;
    }

    // Die Plätze der Runde `ri` schließen an die der Runde `davor` an.
    int platzNach(int ri, int davor, int standard)
    {
        Block &b = block(ri);
        if (davor >= static_cast<int>(m_runden.size()) || davor == ri) {
            b.ohnePlatz = true;
            m_hinweise.push_back(satz("Runde %1: Plätze schließen an eine Runde an, deren Ergebnis fehlt; ohne Platz", ri + 1));
            return standard;
        }
        const int vorn = ersterPlatz(davor);
        if (!b.ohnePlatz && !block(davor).ohnePlatz)
            return vorn + block(davor).belegt;
        if (!b.ohnePlatz)
            m_hinweise.push_back(satz("Runde %1: Plätze schließen an eine Runde ohne Platz an; ohne Platz", ri + 1));
        else
            m_hinweise.push_back(satz("Runde %1: Platzvorgabe im Kreis; ohne Platz", ri + 1));
        b.ohnePlatz = true;
        return standard;
    }

    const std::vector<Rundenteilnahme> &m_runden;
    std::vector<Block> &m_bloecke;
    std::vector<std::string> &m_hinweise;
    std::vector<int> m_spaeterBelegt;
    std::vector<Zustand> m_zustand;
};

// Schritt 3: die Zeilen einer Runde.
class Blockzeilen
{
public:
    Blockzeilen(const Rundenteilnahme &r, int ri, Block &b, const std::set<int> &dq, const Platzregeln &regeln, Gesamtergebnis &g)
        : m_r(r), m_ri(ri), m_b(b), m_dq(dq), m_regeln(regeln), m_g(g), m_platzBleibtFrei(regeln.bleibtFrei(r)), m_zeilenVorher(g.zeilen.size()),
          m_schluessel(r.rangschluessel.empty() ? r.kreuze : r.rangschluessel)
    {
    }

    void schreibe()
    {
        if (m_r.endrunde)
            schreibeEndrunde();
        else
            schreibeKreuzrunde();
        schreibeDisqualifizierte();
        if (m_b.ohnePlatz)
            for (std::size_t k = m_zeilenVorher; k < m_g.zeilen.size(); ++k)
                m_g.zeilen[k].platz = {}, m_g.zeilen[k].freierPlatz = 0;
    }

private:
    bool istDq(std::size_t i) const { return m_dq.count(m_r.startnummern[i]) > 0; }

    // Platzierte der Runde; bleibt der Platz der Disqualifizierten frei, zählen sie bei der Platzvergabe mit.
    std::vector<std::size_t> mitDisqualifizierten() const
    {
        std::vector<std::size_t> l = m_b.raus;
        if (m_platzBleibtFrei)
            l.insert(l.end(), m_b.dqHier.begin(), m_b.dqHier.end());
        return l;
    }

    Ergebniszeile zeile(std::size_t i) const
    {
        Ergebniszeile z;
        z.startnummer = m_r.startnummern[i];
        z.letzteRunde = m_ri;
        return z;
    }

    void schreibeEndrunde()
    {
        // Paare ohne Endplatz (Eingabe fehlt) bekommen keinen Platz und stehen hinten.
        std::vector<std::size_t> gueltig, fehlend;
        for (std::size_t i : mitDisqualifizierten()) {
            const double w = i < m_r.endplaetze.size() ? m_r.endplaetze[i] : 0;
            if (w > 0) {
                gueltig.push_back(i);
            } else {
                fehlend.push_back(i);
                m_g.hinweise.push_back(satz("Endrunde: kein Endplatz für Startnummer %1", m_r.startnummern[i]));
            }
        }
        const std::vector<Platzbereich> bereiche = endrundenplaetze(gueltig);
        std::vector<std::size_t> reihenfolge(gueltig.size());
        for (std::size_t k = 0; k < gueltig.size(); ++k)
            reihenfolge[k] = k;
        std::stable_sort(reihenfolge.begin(), reihenfolge.end(), [&](std::size_t a, std::size_t c) {
            const double wa = m_r.endplaetze[gueltig[a]], wc = m_r.endplaetze[gueltig[c]];
            return wa != wc ? wa < wc : m_r.startnummern[gueltig[a]] < m_r.startnummern[gueltig[c]];
        });
        for (std::size_t k : reihenfolge) {
            if (istDq(gueltig[k]))
                continue; // steht unten mit Status D
            Ergebniszeile z = zeile(gueltig[k]);
            z.platz = bereiche[k];
            z.endplatz = m_r.endplaetze[gueltig[k]];
            m_g.zeilen.push_back(z);
        }
        for (std::size_t i : fehlend)
            m_g.zeilen.push_back(zeile(i));
    }

    std::vector<Platzbereich> endrundenplaetze(const std::vector<std::size_t> &gueltig)
    {
        std::vector<double> werte;
        for (std::size_t i : gueltig)
            werte.push_back(m_r.endplaetze[i]);
        // Ohne disqualifizierte Paare neu durchzählen (C 19.1, Annahme: aufrücken).
        auto bereiche = plaetzeAusEndrunde(werte, m_b.erster);
        for (std::size_t k = 0; k < gueltig.size(); ++k)
            if (istDq(gueltig[k]))
                m_freierPlatz[m_r.startnummern[gueltig[k]]] = bereiche[k].bis;
        // Bleibt der Platz eines Disqualifizierten frei, ist es unter Gleichstehenden der letzte ihrer Plätze,
        // wie in den Kreuzrunden: Die übrigen teilen nur noch die Plätze davor.
        for (std::size_t k = 0; k < gueltig.size() && !m_regeln.alteDqPlaetze; ++k)
            bereiche[k].bis -= static_cast<int>(std::count_if(gueltig.begin(), gueltig.end(),
                                                              [&](std::size_t i) { return m_r.endplaetze[i] == werte[k] && istDq(i); }));
        return bereiche;
    }

    int schluesselVon(std::size_t i) const
    {
        const int hinten = m_r.richtung == Rangrichtung::HoeherBesser ? 0 : hintersterSchluessel(m_r.richtung); // fehlender Wert: 0 Kreuze
        return i < m_schluessel.size() ? m_schluessel[i] : hinten;
    }
    int feinVon(std::size_t i) const { return i < m_r.feinrang.size() ? m_r.feinrang[i] : 0; }
    int kreuzeAus(int schluessel) const { return m_r.richtung == Rangrichtung::HoeherBesser ? std::max(0, schluessel) : schluessel; }

    void schreibeKreuzrunde()
    {
        // C 19.1: Der Platz eines Disqualifizierten bleibt frei, die dahinter behalten ihren. Unter
        // Gleichstehenden ist es der letzte ihrer Plätze.
        std::vector<std::size_t> alle = mitDisqualifizierten();
        std::stable_sort(alle.begin(), alle.end(), [&](std::size_t a, std::size_t c) {
            if (schluesselVon(a) != schluesselVon(c))
                return schluesselBesser(schluesselVon(a), schluesselVon(c), m_r.richtung);
            if (feinVon(a) != feinVon(c))
                return feinVon(a) < feinVon(c);
            if (istDq(a) != istDq(c))
                return istDq(c);
            return m_r.startnummern[a] < m_r.startnummern[c];
        });
        const auto gleich = [&](std::size_t a, std::size_t c) {
            return schluesselVon(a) == schluesselVon(c) && feinVon(a) == feinVon(c) && istDq(a) == istDq(c);
        };
        for (std::size_t i = 0; i < alle.size();) {
            std::size_t j = i;
            while (j < alle.size() && gleich(alle[j], alle[i]))
                ++j;
            const Platzbereich platz{m_b.erster + static_cast<int>(i), m_b.erster + static_cast<int>(j) - 1};
            for (std::size_t k = i; k < j; ++k)
                schreibeAusgeschiedenen(alle[k], platz);
            i = j;
        }
    }

    void schreibeAusgeschiedenen(std::size_t i, const Platzbereich &platz)
    {
        if (istDq(i)) { // Disqualifizierte stehen unten mit Status D
            m_freierPlatz[m_r.startnummern[i]] = platz.bis;
            return;
        }
        Ergebniszeile z = zeile(i);
        z.platz = platz;
        z.kreuze = kreuzeAus(schluesselVon(i));
        z.richtung = m_r.richtung;
        m_g.zeilen.push_back(z);
    }

    // C 19.1: ans Ende der zuletzt getanzten Runde, ohne Platz, Status D.
    // WDSF (dqMitPlatz): letzter Platz der Runde, geteilt, auch in der Endrunde und
    // auch bei einer Disqualifikation nach dem letzten Tanz; die anderen rücken auf.
    void schreibeDisqualifizierte()
    {
        std::vector<std::size_t> &dqHier = m_b.dqHier;
        int naechsterPlatz = m_b.erster + static_cast<int>(m_b.raus.size());
        if (m_platzBleibtFrei)
            naechsterPlatz += static_cast<int>(dqHier.size());
        std::sort(dqHier.begin(), dqHier.end(), [&](std::size_t a, std::size_t c) { return m_r.startnummern[a] < m_r.startnummern[c]; });
        const Platzbereich dqPlatz = m_regeln.dqMitPlatz && !dqHier.empty() ? letzterPlatz(naechsterPlatz) : Platzbereich{};
        for (std::size_t i : dqHier) {
            Ergebniszeile z = zeile(i);
            z.status = Ergebnisstatus::Disqualifiziert;
            if (m_regeln.dqMitPlatz)
                z.platz = dqPlatz;
            else if (m_platzBleibtFrei && !m_regeln.alteDqPlaetze) { // ohne Endplatz: hinter allen der Runde
                const auto frei = m_freierPlatz.find(z.startnummer);
                z.freierPlatz = frei == m_freierPlatz.end() ? naechsterPlatz - 1 : frei->second;
            }
            if (!m_r.endrunde && i < m_schluessel.size()) {
                z.kreuze = kreuzeAus(m_schluessel[i]);
                z.richtung = m_r.richtung;
            }
            m_g.zeilen.push_back(z);
        }
    }

    // Wer vor der Runde zurückzog, hat ebenfalls ihren letzten Platz (HB 1.22): Beide teilen ihn wie in der
    // Rundenwertung, mehrere Letzte sind zulässig (HB 1.11). Annahme OP-5.
    Platzbereich letzterPlatz(int naechsterPlatz)
    {
        Platzbereich p{naechsterPlatz, naechsterPlatz + static_cast<int>(m_b.dqHier.size()) - 1};
        const auto zurueck = [&](int nr) { return enthalten(m_r.letzte, nr); };
        p.von -= static_cast<int>(std::count_if(m_b.raus.begin(), m_b.raus.end(), [&](std::size_t i) { return zurueck(m_r.startnummern[i]); }));
        for (std::size_t k = m_zeilenVorher; k < m_g.zeilen.size(); ++k)
            if (zurueck(m_g.zeilen[k].startnummer) && !m_g.zeilen[k].platz.ohnePlatz())
                m_g.zeilen[k].platz = p;
        return p;
    }

    const Rundenteilnahme &m_r;
    const int m_ri;
    Block &m_b;
    const std::set<int> &m_dq;
    const Platzregeln &m_regeln;
    Gesamtergebnis &m_g;
    const bool m_platzBleibtFrei;
    const std::size_t m_zeilenVorher;
    const std::vector<int> &m_schluessel;
    std::map<int, int> m_freierPlatz; // je Disqualifiziertem, unter Gleichstehenden der letzte ihrer Plätze
};

// Paare, die in einer späteren Runde stehen, aber in der Runde fehlen, aus
// der ihr Feld kommt (bisher: Runde davor), sind entweder gesetzt
// (F I 4.2.4/4.4.4, Sternchen) oder ein Eingabefehler.
void meldeGesetzte(const std::vector<Rundenteilnahme> &runden, std::vector<std::string> &hinweise)
{
    for (std::size_t ri = 1; ri < runden.size(); ++ri) {
        const int feldAus = runden[ri].feldAus;
        const Rundenteilnahme &quelle = runden[feldAus >= 0 && feldAus < static_cast<int>(ri) ? static_cast<std::size_t>(feldAus) : ri - 1];
        for (int nr : runden[ri].startnummern)
            if (!enthalten(quelle.startnummern, nr) && !enthalten(quelle.direktWeiter, nr))
                hinweise.push_back(satz("Startnummer %1 steht in Runde %2, aber nicht in der Runde davor (gesetzt?)", nr, ri + 1));
    }
}

} // namespace

Gesamtergebnis setzeGesamtergebnis(const std::vector<Rundenteilnahme> &runden,
                                   const std::vector<int> &disqualifiziert, bool endrundeOhneAufruecken, bool dqMitPlatz,
                                   bool letzterBleibtLeer, bool alteDqPlaetze)
{
    Gesamtergebnis g;
    if (runden.empty())
        return g;
    const std::set<int> dq(disqualifiziert.begin(), disqualifiziert.end());
    const Platzregeln regeln{endrundeOhneAufruecken, dqMitPlatz, letzterBleibtLeer, alteDqPlaetze};
    std::vector<Block> bloecke = bildeBloecke(runden, dq, regeln);
    for (int ri : Blockfolge(runden, bloecke, g.hinweise).folge())
        Blockzeilen(runden[static_cast<std::size_t>(ri)], ri, bloecke[static_cast<std::size_t>(ri)], dq, regeln, g).schreibe();
    zaehleGeschlagene(g);
    meldeGesetzte(runden, g.hinweise);
    return g;
}

void zaehleGeschlagene(Gesamtergebnis &g)
{
    // C 16.2.2: Zahl der geschlagenen Teilnehmenden je platziertem Paar.
    for (Ergebniszeile &z : g.zeilen) {
        z.geschlagen = -1;
        if (z.status != Ergebnisstatus::Platziert || z.platz.ohnePlatz())
            continue;
        z.geschlagen = static_cast<int>(std::count_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &x) {
            return x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz() && x.platz.von > z.platz.bis;
        }));
    }
}

Stichrundenbedarf pruefeStichrunde(const Gesamtergebnis &ergebnis, int m)
{
    Stichrundenbedarf b;
    if (m <= 0)
        return b;
    for (const auto &z : ergebnis.zeilen) {
        if (z.status != Ergebnisstatus::Platziert || !z.platz.geteilt())
            continue;
        if (z.platz.von <= m && z.platz.bis > m) {
            b.umstritten = z.platz;
            break;
        }
    }
    if (b.umstritten.ohnePlatz())
        return b;
    for (const auto &z : ergebnis.zeilen)
        if (z.status == Ergebnisstatus::Platziert && z.platz == b.umstritten) {
            b.startnummern.push_back(z.startnummer);
            if (z.kreuze < 0)
                b.gleichstandInEndrunde = true;
        }
    b.freiePlaetze = m - b.umstritten.von + 1;
    // 6.5.6.1 verlangt die Stichrunde nur für Gleichstand in Vor- und
    // Zwischenrunden; in der Endrunde gilt 6.8.4 (geteilt).
    b.noetig = !b.gleichstandInEndrunde;
    return b;
}

void verteileBerechtigung(Stichrundenergebnis &s, const std::vector<int> &startnummern, int freiePlaetze)
{
    s.berechtigt.clear();
    s.nichtBerechtigt.clear();
    s.weiterGeteilt.clear();
    std::vector<double> plaetze;
    for (const auto &p : s.auswertung.plaetze)
        plaetze.push_back(p.platz);
    s.rang = plaetzeAusEndrunde(plaetze);
    for (std::size_t i = 0; i < startnummern.size() && i < s.rang.size(); ++i) {
        const Platzbereich &r = s.rang[i];
        if (r.bis <= freiePlaetze)
            s.berechtigt.push_back(startnummern[i]);
        else if (r.von > freiePlaetze)
            s.nichtBerechtigt.push_back(startnummern[i]);
        else
            s.weiterGeteilt.push_back(startnummern[i]); // 6.5.6.3
    }
}

Stichrundenergebnis werteStichrunde(const std::vector<TanzWertungen> &wertungen,
                                    const std::vector<int> &startnummern, int freiePlaetze,
                                    int turniertaenze, const Regelwerk &regeln)
{
    Stichrundenergebnis s;
    if (static_cast<int>(wertungen.size()) != turniertaenze)
        s.hinweise.push_back(satz("Stichrunde mit %1 statt %2 Tänzen; %3 verlangt alle Turniertänze", wertungen.size(),
                                  turniertaenze, tsoFundstelle(regeln, Fundstelle::StichrundeAlleTaenze)));
    for (const auto &h : pruefeEndrunde(wertungen))
        s.hinweise.push_back(h);
    // Plätze wie in der Endrunde, gerechnet mit skating@1 (kern/verfahren.h).
    s.auswertung = findeAuswertung(kSkating)->werteTabelle(wertungen);
    verteileBerechtigung(s, startnummern, freiePlaetze);
    if (!s.weiterGeteilt.empty())
        s.hinweise.push_back(
            satz("Auch nach Skating über den letzten berechtigenden Platz geteilt (%1); wer berechtigt ist, regelt die TSO nicht",
                 fundstelle(regeln, Fundstelle::StichrundeGeteilt)));
    return s;
}

} // namespace tz

#include "auswertung.h"
#include "kern/personalplan.h"
#include "kern/kombiniert.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/paarsperre.h"
#include "kern/stichrunde.h"

#include "kern/annahmen.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/ablauf_intern.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace tz {

namespace {

int indexVon(const Runde &r, int startnummer)
{
    const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), startnummer);
    return it == r.startnummern.end() ? -1 : static_cast<int>(it - r.startnummern.begin());
}

// Wer in dieser Runde steht, aber nie auf der Fläche war (nieGestartet).
std::set<int> nieGestarteteDerRunde(const Turnier &t, const Runde &r)
{
    std::set<int> l;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= 0 && indexVon(r, a.startnummer) >= 0 && nieGestartet(t, a.startnummer))
            l.insert(a.startnummer);
    return l;
}

// Die Plätze eines Tanzes für die Paare `behalten`; die Plätze hinter den entfernten rücken auf.
TanzWertungen ohneStarter(const TanzWertungen &tanz, const std::vector<std::size_t> &behalten, const std::vector<std::size_t> &weg)
{
    TanzWertungen neu;
    for (std::size_t i : behalten) {
        std::vector<int> zeile = i < tanz.size() ? tanz[i] : std::vector<int>();
        for (std::size_t w = 0; w < zeile.size(); ++w) {
            const int original = zeile[w];
            if (original > 0)
                zeile[w] -= static_cast<int>(std::count_if(weg.begin(), weg.end(), [&](std::size_t j) {
                    return j < tanz.size() && w < tanz[j].size() && tanz[j][w] > 0 && tanz[j][w] < original;
                }));
        }
        neu.push_back(std::move(zeile));
    }
    return neu;
}

// Die Skatingrunde ohne einige Paare. Die gespeicherten Wertungen sind Platznummern je
// Wertungsrichter; nach dem Entfernen werden die dahinter liegenden Plätze je
// Tanz und Wertungsrichter komprimiert.
Runde ohneStarter(const Runde &r, const std::set<int> &entfernt)
{
    Runde neu = r;
    neu.startnummern.clear();
    std::vector<std::size_t> behalten, weg;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        if (entfernt.count(r.startnummern[i])) {
            weg.push_back(i);
            continue;
        }
        behalten.push_back(i);
        neu.startnummern.push_back(r.startnummern[i]);
    }
    for (TanzWertungen &tanz : neu.wertungen)
        tanz = ohneStarter(tanz, behalten, weg);
    std::erase_if(neu.ausfaelle, [&](const Rundenausfall &a) { return entfernt.count(a.startnummer) > 0; });
    return neu;
}

// HB 1.4: Beim Aufrücken wird das Skating ohne das disqualifizierte Paar neu ausgewertet.
Rundenteilnahme endrundeOhneDisqualifizierte(const Turnier &t, const Runde &r,
                                             const std::vector<int> &dq)
{
    Rundenteilnahme x;
    x.endrunde = true;
    std::set<int> entfernt = nieGestarteteDerRunde(t, r);
    entfernt.insert(dq.begin(), dq.end());
    const Runde neu = ohneStarter(r, entfernt);
    x.startnummern = neu.startnummern;
    const Endrundenauswertung e = werteEndrundeImTurnier(t, neu);
    for (const Endplatz &p : e.ergebnis.plaetze)
        x.endplaetze.push_back(p.platz);
    // Die DQ-Paare bleiben in der Runde, damit setzeGesamtergebnis sie als
    // Status-D-Zeilen ans Ende setzen kann; sie haben dort keinen Endplatz.
    for (int nr : dq) {
        if (std::find(x.startnummern.begin(), x.startnummern.end(), nr) == x.startnummern.end()) {
            x.startnummern.push_back(nr);
            x.endplaetze.push_back(0);
        }
    }
    return x;
}

} // namespace

// --- Endrunde -----------------------------------------------------------------

bool feldDurchAusfall(const Runde &r, int tanz, int starter)
{
    if (starter < 0 || starter >= static_cast<int>(r.startnummern.size()))
        return false;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.startnummer == r.startnummern[static_cast<std::size_t>(starter)] && tanz >= a.abTanz)
            return true;
    return false;
}

bool feldIstLift(const Turnier &t, const Runde &r, int tanz, int starter, int spalte)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto &wr = effektiveWertungsrichter(t, r);
    if (tanz < 0 || tanz >= static_cast<int>(taenze.size()) || spalte < 0 || spalte >= static_cast<int>(wr.size())
        || starter < 0 || starter >= static_cast<int>(r.startnummern.size()))
        return false;
    for (const Liftwertung &l : r.lifts)
        if (l.startnummer == r.startnummern[static_cast<std::size_t>(starter)]
            && l.tanz == taenze[static_cast<std::size_t>(tanz)]
            && l.wertungsrichterId == wr[static_cast<std::size_t>(spalte)])
            return true;
    return false;
}

namespace {

std::string tanzname(const std::vector<std::string> &taenze, std::size_t d)
{
    return d < taenze.size() ? taenze[d] : satz("Tanz %1", d + 1);
}

// Öffentliche Fassung: mit allen rechnen, Gesperrte erst danach weglassen.
Endrundenauswertung werteOeffentlich(const Turnier &t, const Runde &r)
{
    Endrundenauswertung e = werteEndrundeImTurnier(t.voll ? *t.voll : t, *r.voll);
    for (TanzWertungen &tanz : e.wertungen)
        nurImFeld(tanz, r);
    for (auto &tanz : e.ergebnis.tanzplaetze)
        nurImFeld(tanz, r);
    nurImFeld(e.ergebnis.plaetze, r);
    e.fehler.clear(); // nennen Startnummern; `auswertbar` sagt genug
    e.hinweise.clear();
    return e;
}

// Rang je Tanz nach Tanzpunkten (geteilt = Mittel der Plätze).
double tanzrang(const AjsAuswertung &a, std::size_t tanz, std::size_t paar)
{
    if (a.art == AjsErgebnisart::Plaetze)
        return a.paare[paar].taenze[tanz].tanzplatz;
    int besser = 0, gleich = 0;
    for (const AjsPaarergebnis &q : a.paare) {
        besser += q.taenze[tanz].summe > a.paare[paar].taenze[tanz].summe;
        gleich += q.taenze[tanz].summe == a.paare[paar].taenze[tanz].summe;
    }
    return besser + (gleich + 1) / 2.0;
}

// Absolute Wertung (kern/ajs.h): Platz aus den Gesamtpunkten, keine Skating-Tabelle.
Endrundenauswertung werteAbsolut(const Turnier &t, const Runde &r)
{
    Endrundenauswertung e;
    const AjsAuswertung a = werteAjsRunde(t, r);
    e.vollstaendig = a.vollstaendig;
    e.fehler = a.fehler;
    e.hinweise = a.hinweise;
    e.auswertbar = a.auswertbar;
    for (const AjsPaarergebnis &p : a.paare) {
        Endplatz x = p.skating; // leer bei AJS 3.0
        if (a.art != AjsErgebnisart::Plaetze)
            x.summe = p.gesamt / 1000.0; // nur Anzeige; Platz kommt ganzzahlig aus kern/ajs
        x.platz = p.platz.geteilt() ? (p.platz.von + p.platz.bis) / 2.0 : p.platz.von;
        x.geteilt = p.platz.geteilt();
        e.ergebnis.plaetze.push_back(x);
    }
    // Für Listen, die Tanzplätze erwarten; keine Skating-Wertungen.
    e.wertungen = r.wertungen;
    const std::size_t taenze = a.paare.empty() ? 0 : a.paare.front().taenze.size();
    e.ergebnis.tanzplaetze.assign(taenze, std::vector<double>(a.paare.size(), 0));
    for (std::size_t d = 0; d < taenze; ++d)
        for (std::size_t i = 0; i < a.paare.size(); ++i)
            e.ergebnis.tanzplaetze[d][i] = tanzrang(a, d, i);
    return e;
}

// Wer nie auf der Fläche stand, gehört nicht zum Feld: gewertet wird ohne ihn, seine Zeile bleibt leer (Platz 0).
Endrundenauswertung werteOhneNieGestartete(const Turnier &t, const Runde &r, const std::set<int> &nie)
{
    Endrundenauswertung e = werteEndrundeImTurnier(t, ohneStarter(r, nie));
    const std::vector<int> leer(effektiveWertungsrichter(t, r).size(), 0);
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        if (!nie.count(r.startnummern[i]))
            continue;
        const auto setzeEin = [i](auto &l, const auto &x) {
            if (i <= l.size())
                l.insert(l.begin() + static_cast<std::ptrdiff_t>(i), x);
        };
        for (TanzWertungen &tanz : e.wertungen)
            setzeEin(tanz, leer);
        for (auto &tanz : e.ergebnis.tanzplaetze)
            setzeEin(tanz, 0.0);
        if (e.auswertbar)
            setzeEin(e.ergebnis.plaetze, Endplatz{});
    }
    return e;
}

// Endrunde mit Plätzen: Lifts und Ausfälle eintragen, prüfen, nach Skating werten.
class Platzwertung
{
public:
    Platzwertung(const Turnier &t, const Runde &r)
        : m_t(t), m_r(r), m_taenze(effektiveTaenze(t, r)), m_wr(effektiveWertungsrichter(t, r)), m_paare(static_cast<int>(r.startnummern.size())),
          // Mit WR-Gruppen zählt nur die Gruppe, die auch den Gleichstand löst
          // („untere“ Wertungsrichter, TSO G I 17.6).
          m_gruppen(!r.gleichstandGruppe.empty() && gleichstandGruppeHindernis(t, r).empty())
    {
    }

    Endrundenauswertung werte()
    {
        m_e.wertungen = m_r.wertungen;
        for (std::size_t d = 0; d < m_e.wertungen.size(); ++d)
            for (std::size_t s = 0; s < m_e.wertungen[d].size(); ++s)
                if (trageLiftsEin(d, s))
                    meldeLiftMehrheit(d, m_r.startnummern[s]);
        trageAusfaelleEin();
        m_e.vollstaendig = vollstaendig();
        if (!m_e.vollstaendig)
            return std::move(m_e);
        for (std::size_t d = 0; d < m_e.wertungen.size(); ++d)
            pruefeTanz(d);
        m_e.auswertbar = m_e.fehler.empty();
        if (m_e.auswertbar) {
            m_e.ergebnis = werteEndrunde(m_e.wertungen);
            loeseGleichstandMitGruppe(m_e, m_t, m_r); // nur mit WR-Gruppen (Formation, G I 19.3)
        }
        return std::move(m_e);
    }

private:
    bool istLift(std::size_t tanz, std::size_t starter, std::size_t spalte) const
    {
        return feldIstLift(m_t, m_r, static_cast<int>(tanz), static_cast<int>(starter), static_cast<int>(spalte));
    }

    // Lift: wie die schlechteste Wertung (F I 6.7.2); wahr bei Mehrheit → Disqualifikation Pflicht.
    bool trageLiftsEin(std::size_t d, std::size_t s)
    {
        std::vector<int> &zeile = m_e.wertungen[d][s];
        std::vector<bool> lift;
        for (std::size_t w = 0; w < zeile.size(); ++w) {
            const bool l = istLift(d, s, w);
            const Wrgruppe *g = m_gruppen && w < m_wr.size() ? wrGruppe(m_r, m_wr[w]) : nullptr;
            if (!m_gruppen || (g && g->name == m_r.gleichstandGruppe))
                lift.push_back(l);
            if (l)
                zeile[w] = m_paare;
        }
        return liftMehrheit(lift);
    }

    void meldeLiftMehrheit(std::size_t d, int nr)
    {
        if (m_e.liftMehrheit.empty() || m_e.liftMehrheit.back() != nr)
            m_e.liftMehrheit.push_back(nr);
        m_e.hinweise.push_back(
            m_r.einzelvortrag
                ? satz("Nr. %1: Mehrheit der %2Wertungsrichter erkennt Lift – Disqualifikation Pflicht (TSO G I 17.6)", nr,
                       (m_gruppen ? m_r.gleichstandGruppe + "n " : std::string()))
                : satz("Nr. %1, %2: Mehrheit der Wertungsrichter erkennt Lift – Disqualifikation Pflicht (TSO F I 6.7.2)", nr, tanzname(m_taenze, d)));
    }

    // Ausfälle: ab dem Tanz schlechteste Wertung (F I 6.7.5).
    void trageAusfaelleEin()
    {
        for (const Rundenausfall &a : m_r.ausfaelle) {
            const int i = indexVon(m_r, a.startnummer);
            if (i < 0)
                continue;
            trageAusfallInEndrundeEin(m_e.wertungen, i, a.abTanz);
            m_ausfaelle.push_back({i, a.abTanz});
        }
    }

    bool vollstaendig() const
    {
        const auto zeileVoll = [&](const std::vector<int> &z) {
            return z.size() == m_wr.size() && !z.empty() && std::find(z.begin(), z.end(), 0) == z.end();
        };
        return !m_e.wertungen.empty() && m_paare > 0 && m_e.wertungen.size() == m_taenze.size()
               && std::all_of(m_e.wertungen.begin(), m_e.wertungen.end(), [&](const TanzWertungen &tanz) {
                      return static_cast<int>(tanz.size()) == m_paare && std::all_of(tanz.begin(), tanz.end(), zeileVoll);
                  });
    }

    // Prüfung je Tanz mit den dort ausgefallenen Paaren.
    void pruefeTanz(std::size_t d)
    {
        std::vector<Endrundenausfall> hier;
        for (const auto &a : m_ausfaelle)
            if (static_cast<int>(d) >= a.abTanz)
                hier.push_back({a.starter, 0});
        const TanzWertungen &tanz = m_e.wertungen[d];
        std::vector<Endrundenlift> lifts;
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (std::size_t w = 0; w < tanz[s].size(); ++w)
                if (istLift(d, s, w))
                    lifts.push_back({0, static_cast<int>(s), static_cast<int>(w)});
        for (const std::string &f : pruefeEndrundeMitAusfaellen({tanz}, hier, lifts, {tanzname(m_taenze, d)}))
            m_e.fehler.push_back(f);
    }

    const Turnier &m_t;
    const Runde &m_r;
    const std::vector<std::string> &m_taenze;
    const std::vector<int> &m_wr;
    const int m_paare;
    const bool m_gruppen;
    std::vector<Endrundenausfall> m_ausfaelle;
    Endrundenauswertung m_e;
};

} // namespace

Endrundenauswertung werteEndrundeImTurnier(const Turnier &t, const Runde &r)
{
    if (r.voll)
        return werteOeffentlich(t, r);
    // Weiche nach der Erfassung (kern/verfahren.h), nicht über werteRunde: die
    // Platzbausteine (skating@1, majoritaet@1) rechnen selbst über diese Funktion.
    if (erfassungsart(r) == Erfassungsart::AjsWerte)
        return werteAbsolut(t, r);
    if (const std::set<int> nie = nieGestarteteDerRunde(t, r); !nie.empty())
        return werteOhneNieGestartete(t, r, nie);
    return Platzwertung(t, r).werte();
}

// --- Zettel je Wertungsrichter ------------------------------------------------

Zettelzustand zettelzustand(const Turnier &t, const Runde &r, int wertungsrichterId)
{
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto spalte = static_cast<std::size_t>(std::find(wr.begin(), wr.end(), wertungsrichterId) - wr.begin());
    if (spalte == wr.size())
        return Zettelzustand::Offen;
    if (erfassungsart(r) == Erfassungsart::Plaetze) {
        if (r.startnummern.empty() || r.wertungen.empty() || r.wertungen.size() != effektiveTaenze(t, r).size())
            return Zettelzustand::Offen;
        if (!zettelmaengel(t, r, wertungsrichterId).empty())
            return Zettelzustand::Fehlerhaft;
        bool offen = false;
        for (std::size_t d = 0; d < r.wertungen.size(); ++d) {
            if (r.wertungen[d].size() != r.startnummern.size())
                return Zettelzustand::Offen;
            for (std::size_t s = 0; s < r.wertungen[d].size(); ++s) {
                const auto &zeile = r.wertungen[d][s];
                if ((spalte >= zeile.size() || zeile[spalte] == 0) && !feldDurchAusfall(r, static_cast<int>(d), static_cast<int>(s))
                    && !feldIstLift(t, r, static_cast<int>(d), static_cast<int>(s), static_cast<int>(spalte)))
                    offen = true;
            }
        }
        return offen ? Zettelzustand::Offen : Zettelzustand::Fertig;
    }
    if (std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), wertungsrichterId) == r.erfassteZettel.end())
        return Zettelzustand::Offen;
    return kreuzabweichungen(t, r, wertungsrichterId).empty() ? Zettelzustand::Fertig : Zettelzustand::Abweichend;
}

Summenkontrolle kreuzsummenkontrolle(const Turnier &t, const Runde &r)
{
    Summenkontrolle k;
    k.soll = static_cast<int>(effektiveWertungsrichter(t, r).size() * effektiveTaenze(t, r).size()) * r.zuQualifizieren;
    bool fertig = r.kreuzsummen.size() >= r.startnummern.size();
    for (std::size_t i = 0; i < r.startnummern.size() && i < r.kreuzsummen.size(); ++i) {
        fertig = fertig && (r.kreuzsummen[i] >= 0 || feldDurchAusfall(r, 0, static_cast<int>(i)));
        k.summe += std::max(0, r.kreuzsummen[i]);
    }
    // Wer gar nicht antritt, bekommt kein Kreuz, die Wertungsrichter vergeben trotzdem alle: Die Summe muss stimmen.
    // Erst ein Ausfall während der Runde lässt schon vergebene Kreuze wegfallen.
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    // WDSF HB 1.22: Der Rückzug aus einer früheren Runde steht mit seiner Art auch hier; getanzt hat das Paar nicht mehr.
    const auto uebernommen = [&](const Rundenausfall &a) {
        for (const Runde &x : t.runden) {
            if (&x == &r)
                break;
            for (const Rundenausfall &y : x.ausfaelle)
                if (y.startnummer == a.startnummer)
                    return true;
        }
        return false;
    };
    const bool genau = std::all_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) {
                           return (a.abTanz <= 0 && (a.art == Ausfallart::NichtAngetreten || uebernommen(a))) || a.abTanz >= taenze;
                       }) && static_cast<int>(antretendePaare(r).size()) >= r.zuQualifizieren;
    k.weichtAb = fertig && (r.ausfaelle.empty() || genau ? k.summe != k.soll : k.summe > k.soll);
    return k;
}

std::vector<Kreuzabweichung> kreuzabweichungen(const Turnier &t, const Runde &r, int wertungsrichterId)
{
    std::vector<Kreuzabweichung> l;
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto spalte = static_cast<std::size_t>(std::find(wr.begin(), wr.end(), wertungsrichterId) - wr.begin());
    if (spalte == wr.size() || erfassungsart(r) != Erfassungsart::Kreuze || r.eingabeart != Eingabeart::Einzelkreuze)
        return l;
    int d = 0;
    // Wie abgegeben: Fällt ein angekreuztes Paar später aus, hat der Wertungsrichter trotzdem richtig gekreuzt.
    for (const auto &tanz : r.wertungen) {
        int kreuze = 0;
        for (const auto &zeile : tanz)
            kreuze += spalte < zeile.size() && zeile[spalte] ? 1 : 0;
        if (kreuze != r.zuQualifizieren)
            l.push_back({d, kreuze});
        ++d;
    }
    return l;
}

std::vector<Zettelmangel> zettelmaengel(const Turnier &t, const Runde &r, int wertungsrichterId)
{
    std::vector<Zettelmangel> l;
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto spalte = static_cast<std::size_t>(std::find(wr.begin(), wr.end(), wertungsrichterId) - wr.begin());
    if (spalte == wr.size() || erfassungsart(r) != Erfassungsart::Plaetze)
        return l;
    for (std::size_t d = 0; d < r.wertungen.size(); ++d) {
        if (r.wertungen[d].size() != r.startnummern.size())
            continue;
        std::vector<int> plaetze;
        for (std::size_t s = 0; s < r.wertungen[d].size(); ++s) {
            const auto &zeile = r.wertungen[d][s];
            if (!feldDurchAusfall(r, static_cast<int>(d), static_cast<int>(s))
                && !feldIstLift(t, r, static_cast<int>(d), static_cast<int>(s), static_cast<int>(spalte)))
                plaetze.push_back(spalte < zeile.size() ? zeile[spalte] : 0);
        }
        if (std::find(plaetze.begin(), plaetze.end(), 0) != plaetze.end())
            continue; // Tanz noch in Arbeit
        if (const Platzmaengel m = pruefePlaetze(plaetze); !m.leer())
            l.push_back({m, static_cast<int>(d)});
    }
    return l;
}

// Kennung des Wertungsrichters in Spalte `j`, ohne Kennung die Nummer der Spalte.
static std::string zettelkennung(const Veranstaltung &v, int wertungsrichterId, std::size_t j)
{
    const Wertungsrichter *x = findeWertungsrichter(v, wertungsrichterId);
    return x && !x->kennung.empty() ? x->kennung : std::to_string(j + 1);
}

// AJS mit Skating: doppelt im Finale, gleich an der Grenze.
static std::string unklareWerteText(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const std::vector<AjsUnklar> unklar = ajsUnklareWerte(t, r);
    if (unklar.empty())
        return {};
    const AjsUnklar &u = unklar.front();
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto j = static_cast<std::size_t>(std::find(wr.begin(), wr.end(), u.wertungsrichterId) - wr.begin());
    const std::string text = satz("Zettel %1, %2 – %3", zettelkennung(v, u.wertungsrichterId, j),
                                  tanzname(effektiveTaenze(t, r), static_cast<std::size_t>(u.tanz)), ajsUnklarText(r.ajs, u));
    return unklar.size() > 1 ? satz("%1 (und %2 weitere Stellen)", text, unklar.size() - 1) : text;
}

std::string zettelmaengelText(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    if (erfassungsart(r) == Erfassungsart::AjsWerte)
        return unklareWerteText(v, t, r);
    const auto &wr = effektiveWertungsrichter(t, r);
    const auto &taenze = effektiveTaenze(t, r);
    std::string einzeln, liste;
    int stellen = 0;
    for (std::size_t j = 0; j < wr.size(); ++j) {
        const std::string kennung = zettelkennung(v, wr[j], j);
        std::string wo;
        for (const Zettelmangel &m : zettelmaengel(t, r, wr[j])) {
            const std::string tanz = tanzname(taenze, static_cast<std::size_t>(m.tanz));
            wo += (wo.empty() ? "" : ", ") + tanz;
            if (++stellen == 1)
                einzeln = satz("Zettel %1, %2 – %3", kennung, tanz, platzmaengelText(m));
        }
        if (!wo.empty())
            liste += (liste.empty() ? "" : ", ") + kennung + " (" + wo + ")";
    }
    return stellen > 1 ? satz("Plätze doppelt oder fehlend auf Zettel %1", liste) : einzeln;
}

// --- Kreuzrunde ---------------------------------------------------------------

bool kreuzeOhneZettelstand(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.zettelstandBekannt || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty() || !r.digitalAbgegeben.empty()
        || r.eingabeart != Eingabeart::Einzelkreuze || !kreuzeLiegenVor(r))
        return false;
    if (t.ablauf.zustand == Ablaufzustand::Unbestimmt || !r.beendet.empty() || ri + 1 < static_cast<int>(t.runden.size()))
        return true;
    if (!rundenOhneCheckin(t)) // live zählt der bestätigte Zettel
        return false;
    const std::size_t nw = effektiveWertungsrichter(t, r).size();
    for (const auto &tanz : r.wertungen)
        for (std::size_t w = 0; w < nw; ++w)
            if (std::count_if(tanz.begin(), tanz.end(), [w](const auto &zeile) { return w < zeile.size() && zeile[w] != 0; }) != r.zuQualifizieren)
                return false;
    return true;
}

std::string kreuzrundeUnvollstaendig(const Turnier &t, const Runde &r)
{
    if (r.startnummern.empty())
        return satz("Die Runde hat keine Paare.");
    if (r.eingabeart == Eingabeart::Kreuzsumme) {
        int offen = 0;
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            offen += (i >= r.kreuzsummen.size() || r.kreuzsummen[i] < 0) && !feldDurchAusfall(r, 0, static_cast<int>(i));
        return offen ? satz("Noch %1 Kreuzsummen offen.", offen) : r.begegnungen ? offeneBegegnung(t, r) : std::string();
    }
    const auto &wr = effektiveWertungsrichter(t, r);
    if (wr.empty())
        return satz("Der Runde sind keine Wertungsrichter zugeteilt.");
    std::vector<std::string> offen;
    for (int id : wr)
        if (std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) == r.erfassteZettel.end())
            offen.push_back(std::to_string(id));
    if (offen.empty())
        return r.begegnungen ? offeneBegegnung(t, r) : std::string();
    return satz("Noch %1 von %2 Wertungsrichterzetteln nicht vollständig eingegeben.", offen.size(), wr.size());
}

Schnittrahmen schnittrahmen(const Turnier &t, int ri)
{
    Schnittrahmen s;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return s;
    s.paareDerVorrunde = gestarteteDerRunde(t.runden.front());
    s.paareImTurnier = static_cast<int>(t.runden.front().startnummern.size()); // Höchstzahl der Zwischenrunden: wie Rundenplan und Kreuzvorgaben
    for (int i = 0; i <= ri; ++i)
        if (const Runde &x = t.runden[static_cast<std::size_t>(i)]; x.art == Rundenart::Zwischenrunde && x.direktWeiter.empty())
            ++s.getanzteZwischenrunden;
    s.gleichstandAmTeilerVorher = mehrAlsVerlangt(t, ri);
    // auswahlDurchTurnierleiter (6.5.4.5) setzt schnittanalyse aus der Regeldatei.
    return s;
}

static Schnittrahmen schnittrahmenNachTso(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    Schnittrahmen rahmen = schnittrahmen(t, ri);
    rahmen.regeln = &regeln;
    rahmen.turnierart = t.turnierart;
    // 6.5.4.5: freie Auswahl durch den Turnierleiter in den Turnierformen der Regeldatei.
    const auto &formen = regeln.regeln.runden.gleichstand.auswahlFormen;
    rahmen.auswahlDurchTurnierleiter = std::find(formen.begin(), formen.end(), t.turnierform) != formen.end();
    if (sternchenWirksam(t, regeln)) { // F I 4.2.4, 4.4.4, 6.5.1.1, 6.5.4.1
        rahmen.paareImTurnier = sternchenPaareImTurnier(t, true);
        rahmen.gesetzteFuerNaechsteRunde = static_cast<int>(sternchenpaareFuerRunde(t, ri + 2, regeln).size());
        if (ri > 0) {
            // In diese Runde eingesetzte Sternchenpaare sind kein Gleichstand am
            // Teiler der vorigen Runde (6.5.4.3).
            const Runde &vorher = t.runden[static_cast<std::size_t>(ri) - 1];
            int eingesetzt = 0;
            for (int nr : sternchenpaareFuerRunde(t, ri + 1, regeln))
                eingesetzt += std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end()
                              && std::find(vorher.startnummern.begin(), vorher.startnummern.end(), nr)
                                     == vorher.startnummern.end();
            rahmen.gleichstandAmTeilerVorher = istAuswahlrunde(vorher) && vorher.zuQualifizieren > 0
                                               && static_cast<int>(r.startnummern.size()) - eingesetzt
                                                      > vorher.zuQualifizieren;
        }
    }
    return rahmen;
}

// Schnitt nach WDSF E.8.1.2; `vorgabe`: so viele Paare sollten weiterkommen.
static Schnittanalyse wdsfSchnitte(const Vorrundenergebnis &e, int vorgabe, const Regelwerk &regeln)
{
    Schnittanalyse a;
    const auto &rr = regeln.regeln.runden;
    // Nach Ausfällen und Disqualifikationen können weniger Paare übrig sein, als weiterkommen sollten: dann alle.
    const int ziel = std::min(vorgabe, static_cast<int>(e.reihenfolge.size()) - e.abwesend);
    if (ziel < 2)
        return a;
    a.basis = bestimmeNaechsteRunde(e, ziel, {}, regeln);
    a.basis.moeglicheSchnitte = e.moeglicheSchnitte;
    const bool finale = ziel <= rr.endrundePaare;
    const auto art = finale ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
    const auto &schnitte = e.moeglicheSchnitte;
    const auto abZiel = std::lower_bound(schnitte.begin(), schnitte.end(), ziel);
    if (abZiel == schnitte.end())
        return a;
    if (!finale || *abZiel == ziel) {
        a.optionen.push_back({*abZiel, art, Zulaessigkeit::Pflicht,
                              ziel < vorgabe ? satz("Nach Ausfällen oder Disqualifikationen sind nicht mehr Paare übrig: Alle kommen weiter.")
                              : *abZiel == ziel
                                  ? satz("Kreuzvorgabe erreicht (WDSF E.8.1.2).")
                                  : satz("Alle am Schnitt gleichplatzierten Paare kommen weiter (WDSF E.8.1.2).")});
        a.vorschlag = 0;
    } else {
        a.basis.entscheidung = Entscheidung::Turnierleitung;
        const std::string grund = satz("Die Chairperson entscheidet bei Gleichstand am Finalschnitt (WDSF E.8.1.2).");
        if (abZiel != schnitte.begin() && *std::prev(abZiel) >= 2)
            a.optionen.push_back({*std::prev(abZiel), art, Zulaessigkeit::Turnierleitung, grund});
        if (*abZiel <= rr.endrundeHoechstens)
            a.optionen.push_back({*abZiel, art, Zulaessigkeit::Turnierleitung, grund});
        // Darunter bliebe höchstens ein Paar, darüber wären es zu viele für die Endrunde: Ohne diese Option stünde das
        // Turnier. Annahme: weitere Runde mit allen Gleichstehenden, wie E.8.1.2 es vor den anderen Runden verlangt.
        if (a.optionen.empty())
            a.optionen.push_back({*abZiel, Rundenziel::Zwischenrunde, Zulaessigkeit::Turnierleitung,
                                  satz("Wegen des Gleichstands ist keine Zahl für die Endrunde möglich (höchstens %1): weitere Runde mit allen "
                                       "Gleichstehenden nach Entscheidung der Chairperson mit Begründung.",
                                       rr.endrundeHoechstens)});
    }
    return a;
}

static Schnittanalyse schnitteDerKreuzphase(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln)
{
    const std::string &k = p.auswahl->kennung;
    if (k == kAufsteiger)
        return aufsteigerschnitte(t, ri, p);
    if (k == kBegegnung)
        return begegnungsschnitte(t, ri, p);
    if (k == kRundenstaerke)
        return staerkeschnitte(t, ri, p);
    return k == kKreuzschnitt ? kreuzschnitte(t, ri, p, regeln) : mehrheitsschnitte(t, ri, p, regeln);
}

Schnittanalyse schnittanalyse(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (folgtHoffnungsrunde(t, ri) || folgtKleinesFinale(t, ri))
        return direktschnitte(t, ri);
    if (const Phase *p = zielzahlphase(t, ri, regeln))
        return zielzahlschnitte(t, ri, *p, regeln);
    if (const Phase *p = kreuzphase(t, ri, regeln))
        return schnitteDerKreuzphase(t, ri, *p, regeln);
    const Vorrundenergebnis e = vorrundenergebnis(t, ri);
    if (nachWdsfPlan(t, regeln))
        return wdsfSchnitte(e, r.zuQualifizieren, regeln);
    return analysiereSchnitte(e, r.zuQualifizieren, schnittrahmenNachTso(t, ri, regeln), regeln);
}

std::string kreuzvorgabeHinweis(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (verbandDesTurniers(t) != Verband::DTV || ri < 0 || ri >= static_cast<int>(t.runden.size()) || folgtHoffnungsrunde(t, ri)
        || folgtKleinesFinale(t, ri) || kreuzphase(t, ri, regeln) || zielzahlphase(t, ri, regeln))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Schnittrahmen s = schnittrahmenNachTso(t, ri, regeln);
    const int n = gestarteteDerRunde(r), grenze = regeln.regeln.runden.gleichstand.groesstmoeglicheNachZwischenrunden;
    // Dieselben Ausnahmen wie beim Schnitt: freie Auswahl, Gleichstand am Teiler davor, nach der zweiten Zwischenrunde.
    if (!istAuswahlrunde(r) || r.zuQualifizieren < 2 || s.auswahlDurchTurnierleiter || s.gleichstandAmTeilerVorher
        || (grenze > 0 && s.getanzteZwischenrunden >= grenze) || 2 * (r.zuQualifizieren + s.gesetzteFuerNaechsteRunde) >= n)
        return {};
    return satz("Weniger als die Hälfte der %1 Paare der Runde (TSO F I 6.5.4.1)", n);
}

int schnittoption(const Schnittanalyse &a, int paare)
{
    int best = -1;
    for (std::size_t i = 0; i < a.optionen.size(); ++i) {
        const Schnittoption &o = a.optionen[i];
        if (o.paare != paare)
            continue;
        if (best < 0 || o.zulaessigkeit < a.optionen[static_cast<std::size_t>(best)].zulaessigkeit)
            best = static_cast<int>(i);
    }
    return best;
}

bool schnittBrauchtBegruendung(const Schnittanalyse &a, int paare)
{
    const int i = schnittoption(a, paare);
    if (i < 0)
        return true;
    const Schnittoption &o = a.optionen[static_cast<std::size_t>(i)];
    return o.zulaessigkeit == Zulaessigkeit::Turnierleitung || o.zulaessigkeit == Zulaessigkeit::Unzulaessig;
}

// --- Gesamtergebnis und Aufstieg ---------------------------------------------

int plaetzeVorDerEndrunde(const Turnier &t, const Runde &r)
{
    if (r.plaetze.anschliessendAn.empty())
        return 0;
    if (t.voll && r.voll)
        return plaetzeVorDerEndrunde(*t.voll, *r.voll);
    // Aus dem Gesamtergebnis, damit überall dieselbe Zahl steht.
    int erster = 0;
    for (const Ergebniszeile &z : gesamtergebnisOhneStichrunden(t).zeilen)
        if (!z.platz.ohnePlatz() && std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer) != r.startnummern.end())
            erster = erster ? std::min(erster, z.platz.von) : z.platz.von;
    return std::max(0, erster - 1);
}

std::map<int, Platzbereich> plaetzeImGesamt(const Gesamtergebnis &g, int ri)
{
    std::map<int, Platzbereich> m;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.letzteRunde == ri && !z.platz.ohnePlatz())
            m[z.startnummer] = z.platz;
    return m;
}

std::string platzMitStatus(const Ergebniszeile &z)
{
    if (z.status != Ergebnisstatus::Disqualifiziert)
        return platzText(z.platz);
    return z.platz.ohnePlatz() ? std::string("D") : platzText(z.platz) + " D";
}

std::vector<std::size_t> endrundenAnzeigefolge(const Turnier &t, const Runde &r, const std::vector<Endplatz> &plaetze)
{
    const std::vector<int> dqListe = disqualifizierte(t);
    const std::set<int> dq(dqListe.begin(), dqListe.end());
    const std::set<int> nie = nieGestarteteDerRunde(t, r);
    std::vector<std::size_t> folge;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        if (!nie.count(r.startnummern[i]))
            folge.push_back(i);
    auto platz = [&](std::size_t i) { return i < plaetze.size() ? plaetze[i].platz : 1e9; };
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) {
        const bool da = dq.count(r.startnummern[a]) > 0, db = dq.count(r.startnummern[b]) > 0;
        if (da != db)
            return db; // nicht disqualifiziert zuerst
        if (platz(a) != platz(b))
            return platz(a) < platz(b);
        return r.startnummern[a] < r.startnummern[b];
    });
    return folge;
}

std::vector<int> disqualifizierte(const Turnier &t)
{
    std::vector<int> d;
    for (const Runde &r : t.runden)
        for (const Rundenausfall &a : r.ausfaelle)
            if (a.art == Ausfallart::Disqualifikation
                && std::find(d.begin(), d.end(), a.startnummer) == d.end())
                d.push_back(a.startnummer);
    // Disqualifikation wegen Schrittbegrenzung (F I 10.2.3/10.2.4) wirkt wie
    // jede Disqualifikation (Teil C 19.1).
    for (const Runde &r : t.runden)
        for (const Schrittvermerk &x : r.schrittvermerke)
            if (x.disqualifikation && std::find(d.begin(), d.end(), x.startnummer) == d.end())
                d.push_back(x.startnummer);
    for (const Runde &r : t.runden) // Trickbegrenzung (G I 8.3.1), ebenso
        for (const Trickvermerk &x : r.trickvermerke)
            if (x.disqualifikation && std::find(d.begin(), d.end(), x.startnummer) == d.end())
                d.push_back(x.startnummer);
    return d;
}

std::vector<Ausfall> alleAusfaelle(const Turnier &t)
{
    std::vector<Ausfall> l;
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        for (const Rundenausfall &a : t.runden[i].ausfaelle)
            l.push_back({a.startnummer, static_cast<int>(i), a.abTanz, a.art, a.entschuldigt, a.begruendung});
    return l;
}

// Sichtung: eingestuft wird in Klassen, Plätze gibt es nicht (kern/ajs.h istSichtung).
static Gesamtergebnis ohnePlaetzeDerSichtung(Gesamtergebnis g, const Turnier &t)
{
    if (istSichtung(t))
        for (Ergebniszeile &z : g.zeilen) {
            z.platz = {};
            z.geschlagen = -1;
        }
    return g;
}

Gesamtergebnis gesamtergebnisImTurnier(const Turnier &t)
{
    if (t.voll)
        return ohneVerborgene(gesamtergebnisImTurnier(*t.voll), t);
    Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
    wendeStichrundenAn(g, t);
    return ohnePlaetzeDerSichtung(std::move(g), t);
}

Gesamtergebnis gesamtergebnisImTurnier(const Turnier &t, const Regelwerk &regeln)
{
    if (t.voll)
        return ohneVerborgene(gesamtergebnisImTurnier(*t.voll, regeln), t);
    Gesamtergebnis g = gesamtergebnisOhneStichrunden(t, &regeln);
    wendeStichrundenAn(g, t);
    return ohnePlaetzeDerSichtung(std::move(g), t);
}

Gesamtergebnis gesamtergebnisOhneStichrunden(const Turnier &t)
{
    // Ohne Veranstaltung: WDSF und TAF nach der Fassung zum Turnierdatum, DTV wie bisher
    // (dort entspricht „letzter“ der Annahme endrundeDisqualifiziertBleibtLetzter).
    const Regelwerk *r = nullptr;
    if (const Verband verband = verbandDesTurniers(t); verband != Verband::DTV)
        r = findeRegelwerk(verband, fassungFuerDatum(verband, t.datum));
    return gesamtergebnisOhneStichrunden(t, r);
}

namespace {

// Die Runden eines Turniers, wie setzeGesamtergebnis sie braucht.
class Rundenfolge
{
public:
    Rundenfolge(const Turnier &t, const std::string &dqArt) : m_t(t), m_dqArt(dqArt)
    {
        for (std::size_t ri = 0; ri < t.runden.size(); ++ri)
            if (!nimmRunde(t.runden[ri], static_cast<int>(ri)))
                break;
        // Läuft die Hoffnungsrunde noch, fehlt die Runde danach oder ist sie eine noch nicht auswertbare Endrunde, zählen
        // die direkt Qualifizierten in keiner weiteren Runde: Sie teilen die ersten Plätze, vor allen aus der Hoffnungsrunde.
        m_hoffnung = static_cast<int>(m_runden.size()) - 1;
        m_direktOffen = m_hoffnung >= 1 && !t.runden[static_cast<std::size_t>(m_hoffnung)].direktWeiter.empty();
        if (m_direktOffen) {
            Rundenteilnahme x;
            x.startnummern = direktQualifizierte(t, m_hoffnung);
            x.kreuze.assign(x.startnummern.size(), 0);
            m_runden.push_back(std::move(x));
        }
    }

    const std::vector<Rundenteilnahme> &runden() const { return m_runden; }

    void bereinige(Gesamtergebnis &g) const
    {
        if (m_direktOffen)
            for (Ergebniszeile &z : g.zeilen)
                if (z.letzteRunde > m_hoffnung)
                    setzeRundeDavor(z);
        if (!m_nochOffen.empty())
            std::erase_if(g.zeilen, [&](const Ergebniszeile &z) {
                return std::find(m_nochOffen.begin(), m_nochOffen.end(), z.startnummer) != m_nochOffen.end();
            });
    }

private:
    // Falsch: Die Folge endet mit dieser Runde.
    bool nimmRunde(const Runde &r, int ri)
    {
        // Platzerfassung (Skating-Endrunde): Disqualifizierte rücken nach WDSF HB 1.4 auf.
        if (erfassungsart(r) == Erfassungsart::Plaetze && m_dqArt == "aufruecken")
            if (const std::vector<int> dqHier = disqualifizierteDerRunde(r); !dqHier.empty()) {
                nimm(endrundeOhneDisqualifizierte(m_t, r, dqHier), ri);
                return true;
            }
        // Rechenbaustein der Runde (kern/verfahren.h): Kreuzsumme, Skating oder AJS.
        // Kreuzsummen sind immer verwendbar; ohne auswertbares Ergebnis endet die Folge.
        // AJS außerhalb der Endrunde: Ausgeschiedene nach Gesamtpunkten (Annahme AJS-A9;
        // Rangschlüssel in Tausendsteln, Richtung aus dem Baustein).
        const Rundenergebnis e = werteRunde(m_t, r);
        if (e.auswertbar)
            nimm(teilnahme(r, e), ri);
        else if (davorNochOffen(r, ri))
            nimmOffeneEndrunde(r, ri);
        return e.auswertbar;
    }

    void nimm(Rundenteilnahme x, int ri)
    {
        uebernehmePhase(x, m_t, ri); // Platzbereich, Feldherkunft (Schritt 3)
        m_runden.push_back(std::move(x));
    }

    std::vector<int> disqualifizierteDerRunde(const Runde &r) const
    {
        std::vector<int> l;
        const std::vector<int> dq = disqualifizierte(m_t);
        for (int nr : r.startnummern)
            if (std::find(dq.begin(), dq.end(), nr) != dq.end())
                l.push_back(nr);
        return l;
    }

    // Kleines Finale gewertet, Großes (`r`) noch nicht.
    bool davorNochOffen(const Runde &r, int ri) const
    {
        const std::string phase = phaseDerRunde(m_t, ri);
        return istPlatzierungsrunde(r)
               && std::any_of(m_t.runden.begin(), m_t.runden.begin() + ri,
                              [&](const Runde &v) { return istPlatzierungsrunde(v) && v.plaetze.anschliessendAn == phase; });
    }

    // Die Zahl der Starter des Großen Finales bestimmt, wo die Plätze des
    // Kleinen beginnen. Seine Starter selbst haben noch kein Ergebnis.
    void nimmOffeneEndrunde(const Runde &r, int ri)
    {
        Rundenteilnahme x;
        x.startnummern = r.startnummern;
        x.endrunde = true;
        // „+1“: Der Sieger des Kleinen Finales gehört ins Große, auch solange er dort noch nicht eingetragen ist.
        for (int nr : siegerDesKleinenFinales(m_t, ri - 1))
            if (std::find(x.startnummern.begin(), x.startnummern.end(), nr) == x.startnummern.end())
                x.startnummern.push_back(nr);
        x.endplaetze.assign(x.startnummern.size(), (static_cast<double>(x.startnummern.size()) + 1) / 2);
        m_nochOffen = x.startnummern;
        nimm(std::move(x), ri);
    }

    Rundenteilnahme teilnahme(const Runde &r, const Rundenergebnis &e) const
    {
        Rundenteilnahme x;
        x.endrunde = e.art == Ergebnisart::Platz;
        x.richtung = e.richtung;
        const std::map<int, int> redance = x.endrunde ? std::map<int, int>{} : feinrangDerRunde(m_t, r);
        for (std::size_t i = 0; i < e.starter.size(); ++i) {
            const Rundenergebniszeile &z = e.starter[i];
            const int nr = r.startnummern[i];
            if (nieGestartet(m_t, nr))
                continue;
            x.startnummern.push_back(nr);
            if (z.letzter)
                x.letzte.push_back(nr);
            if (x.endrunde) {
                x.endplaetze.push_back(z.endplatz);
                continue;
            }
            if (!redance.empty()) {
                const auto it = redance.find(nr);
                x.feinrang.push_back(it == redance.end() ? 0 : it->second);
            }
            x.rangschluessel.push_back(z.letzter ? hintersterSchluessel(e.richtung) : z.rangschluessel); // Rückzug vor der Runde/DQ: hinten
        }
        return x;
    }

    // Direkt Qualifizierte haben zuletzt die Runde vor der Hoffnungsrunde getanzt.
    void setzeRundeDavor(Ergebniszeile &z) const
    {
        const Rundenteilnahme &vor = m_runden[static_cast<std::size_t>(m_hoffnung) - 1];
        const auto it = std::find(vor.startnummern.begin(), vor.startnummern.end(), z.startnummer);
        const std::size_t i = static_cast<std::size_t>(it - vor.startnummern.begin());
        z.letzteRunde = m_hoffnung - 1;
        z.kreuze = i < vor.rangschluessel.size() ? vor.rangschluessel[i] : -1;
        z.richtung = vor.richtung;
    }

    const Turnier &m_t;
    const std::string &m_dqArt;
    std::vector<Rundenteilnahme> m_runden;
    std::vector<int> m_nochOffen; // Starter einer angesetzten, noch nicht gewerteten Platzierung
    int m_hoffnung = -1;
    bool m_direktOffen = false;
};

} // namespace

Gesamtergebnis gesamtergebnisOhneStichrunden(const Turnier &t, const Regelwerk *regeln)
{
    if (t.voll)
        return ohneVerborgene(gesamtergebnisOhneStichrunden(*t.voll, regeln), t);
    const std::string dqArt = regeln ? regeln->regeln.schalter.dqPlatzEndrunde : std::string();
    const Rundenfolge folge(t, dqArt);
    const bool ohneAufruecken = dqArt == "letzterDerRunde" ? true
                                : dqArt == "aufruecken" || dqArt == "letzterBleibtLeer" ? false
                                                          : annahmen().endrundeDisqualifiziertBleibtLetzter;
    Gesamtergebnis g = setzeGesamtergebnis(folge.runden(), disqualifizierte(t), ohneAufruecken, dqArt == "letzterDerRunde",
                                           dqArt == "letzterBleibtLeer", alteDqPlaetze(t));
    folge.bereinige(g);
    return g;
}

int turnierrangImTurnier(const Turnier &t, const Aufstiegstabelle &tab)
{
    if (t.ablauf.turnierrang == "I")
        return 1;
    if (t.ablauf.turnierrang == "II")
        return 2;
    return tab.turnierrang(t.turnierform);
}

std::vector<Aufstiegszeile> aufstiegImTurnier(const Turnier &t, const Gesamtergebnis &g, const Aufstiegstabelle &tab,
                                              const std::vector<int> &ohneAufstieg)
{
    Aufstiegsturnier at;
    if (t.wettbewerbsart.empty() || t.wettbewerbsart == "Einzel") // die Tabelle gilt für Paare (Anhang 5 zu F I)
        at.startgruppe = aufstiegsStartgruppe(t.startgruppe);
    at.turnierart = aufstiegsTurnierart(t.turnierart);
    at.startklasse = t.startklasse;
    const int rang = turnierrangImTurnier(t, tab);
    at.ersterOrdnung = rang != 2;
    // Ohne Startbuchstand (Entscheidung des Nutzers 2026-12-19: Aufstieg
    // rechnet der Verband): „Aufstieg erreicht“ bleibt unbekannt.
    std::vector<Aufstiegseingabe> e = aufstiegseingaben(g);
    std::vector<Aufstiegszeile> z = berechneAufstieg(at, e, tab);
    if (istBreitensportwettbewerb(t)) {
        for (Aufstiegszeile &x : z) {
            x.punkte = 0;
            x.platzierung = false;
            x.aufstieg = Dreiwert::Nein;
            x.hinweis = satz("Breitensportwettbewerb: keine Aufstiegspunkte und -plätze");
        }
        return z;
    }
    if (rang == 0)
        for (Aufstiegszeile &x : z)
            if (x.hinweis.empty())
                x.hinweis = satz("Turnierrang der Turnierform „%1“ unbekannt, als I. Ordnung gerechnet", t.turnierform);
    if (at.startgruppe.empty() || at.turnierart.empty())
        for (Aufstiegszeile &x : z) {
            x.platzierung = false;
            x.aufstieg = Dreiwert::Unbekannt;
            x.hinweis
                = satz("Startgruppe „%1“/Turnierart „%2“ nicht in der Aufstiegstabelle: Platzierung/Aufstieg nicht berechenbar",
                       t.startgruppe, t.turnierart);
        }
    for (Aufstiegszeile &x : z)
        if (std::find(ohneAufstieg.begin(), ohneAufstieg.end(), x.startnummer) != ohneAufstieg.end()) {
            x.punkte = 0;
            x.platzierung = false;
            x.aufstieg = Dreiwert::Nein;
            x.hinweis = satz("Equality-Paar: ohne Aufstiegswertung (TSO Anhang 8, Pilot DVET)");
        }
    return z;
}

// --- Wertungsgericht -----------------------------------------------------------

bool geradeWertungsrichterzahlVorgesehen(const Turnier &t)
{
    return t.wettbewerbsart == "Formation" || t.wettbewerbsart == "Solo-Formation"
           || std::any_of(t.runden.begin(), t.runden.end(), istAjsRunde);
}

std::string vereinsneutral(const Turnier &t, const Regelwerk &regeln)
{
    const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart);
    if (!w)
        return {};
    const auto passt = [](const std::vector<std::string> &l, const std::string &x) { return l.empty() || std::find(l.begin(), l.end(), x) != l.end(); };
    const auto &n = w->wertungsrichtereinsatz.neutral;
    return std::any_of(n.begin(), n.end(), [&](const auto &b) { return passt(b.turnierformen, t.turnierform) && passt(b.startklassen, t.startklasse); })
               ? regeln.regeln.fundstellenPraefix + " " + w->wertungsrichtereinsatz.neutralFundstelle
               : std::string();
}

bool istTrainer(const Starter &team, const std::string &name)
{
    // Freier Text („Anna Muster und Ben Beispiel“): ganzer Name, nicht nur ein Teil davon.
    if (name.find(' ') == std::string::npos)
        return false;
    const auto buchstabe = [&](std::size_t i) {
        return i < team.trainer.size() && (std::isalnum(static_cast<unsigned char>(team.trainer[i])) || static_cast<unsigned char>(team.trainer[i]) >= 0x80);
    };
    for (std::size_t i = team.trainer.find(name); i != std::string::npos; i = team.trainer.find(name, i + 1))
        if ((i == 0 || !buchstabe(i - 1)) && !buchstabe(i + name.size()))
            return true;
    return false;
}

namespace {

// Wertungsrichter, die einen Starter des Turniers trainieren.
void findeTrainer(const Veranstaltung &v, const Turnier &t, const Starter &s, const std::string &fundstelle, Wertungsgerichtslage &l)
{
    for (int id : t.wertungsrichterIds)
        if (const Wertungsrichter *r = findeWertungsrichter(v, id); r && istTrainer(s, r->name))
            l.trainer.push_back({r->kennung, anzeigename(s), fundstelle});
}

void sammleVereine(const Veranstaltung &v, const Turnier &t, Wertungsgerichtslage &l)
{
    std::set<std::string> vereine;
    std::set<std::pair<std::string, std::string>> mitLtv;
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = startet(m) ? findeStarter(v, m.starterId) : nullptr; s && !s->verein.name.empty()) {
            vereine.insert(s->verein.name);
            mitLtv.insert({s->verein.name, s->verein.ltv});
        }
    for (const auto &[name, ltv] : mitLtv)
        l.startervereine.push_back({name, ltv, {}});
    l.vereineDerStarter.assign(vereine.begin(), vereine.end());
}

using Aktive = std::multimap<std::string, const Person *>;

void nimmAktiven(Aktive &aktiv, const Person &p)
{
    if (!p.vorname.empty() || !p.nachname.empty())
        aktiv.emplace(p.vorname + " " + p.nachname, &p);
}

// Wer am Tag des Turniers irgendwo startet.
Aktive aktiveAmTag(const Veranstaltung &v, const Turnier &t)
{
    Aktive aktiv;
    for (const Turnier &x : v.turniere) {
        if ((!t.datum.empty() && x.datum != t.datum) || (x.id != t.id && x.ablauf.zustand == Ablaufzustand::Ausgefallen))
            continue;
        for (const Meldung &m : x.meldungen) {
            const Starter *s = startet(m) ? findeStarter(v, m.starterId) : nullptr;
            if (!s)
                continue;
            nimmAktiven(aktiv, s->partner);
            nimmAktiven(aktiv, s->partnerin);
            for (const Aktiver &a : s->aufstellung) // Team: wer zur Startaufstellung gehört
                if (a.startet)
                    nimmAktiven(aktiv, a.person);
        }
    }
    return aktiv;
}

// Haben beide eine Nummer und sind sie verschieden, ist es ein anderer Mensch gleichen Namens (R3-GV-1).
bool istAndere(const Wertungsrichter &w, const Person &p)
{
    return (!w.verbandsId.empty() && !p.dtvId.empty()) ? w.verbandsId != p.dtvId
                                                       : !w.wdsfId.empty() && !p.wdsfId.empty() && w.wdsfId != p.wdsfId;
}

// Dieselbe Nummer ist derselbe Mensch, auch wenn der Name anders geschrieben ist (R4-BC-3).
bool istDieselbe(const Wertungsrichter &w, const Person &p)
{
    return (!w.verbandsId.empty() && !p.dtvId.empty()) ? w.verbandsId == p.dtvId : !w.wdsfId.empty() && w.wdsfId == p.wdsfId;
}

void sammlePersonen(const Veranstaltung &v, const Turnier &t, Wertungsgerichtslage &l)
{
    const Aktive aktiv = aktiveAmTag(v, t);
    std::set<std::string> namen; // der Tanzenden, auch unter der Schreibweise des Wertungsrichters
    for (const auto &[name, person] : aktiv)
        namen.insert(name);
    for (int id : t.wertungsrichterIds) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        if (!w)
            continue;
        const auto [von, bis] = aktiv.equal_range(w->name);
        const bool tanzt = std::ranges::any_of(aktiv, [&](const auto &x) { return istDieselbe(*w, *x.second); });
        if (tanzt)
            namen.insert(w->name);
        const bool namensvetter = !tanzt && std::all_of(von, bis, [&](const auto &x) { return istAndere(*w, *x.second); });
        l.wertungsrichter.push_back({w->kennung, w->verein.name, namensvetter ? std::string() : w->name, w->verein.ltv, w->verein.nation});
    }
    l.personenAktivAmTag.assign(namen.begin(), namen.end());
}

} // namespace

Wertungsgerichtslage wertungsgerichtslage(const Veranstaltung &v, const Turnier &t, int soll)
{
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    Wertungsgerichtslage l;
    l.sollAnzahl = soll;
    l.abweichungGenehmigt = t.ablauf.abweichungGenehmigt;
    l.geradeVorgesehen = geradeWertungsrichterzahlVorgesehen(t);
    l.wdsf = verbandDesTurniers(t) == Verband::WDSF;
    l.taf = verbandDesTurniers(t) == Verband::TAF;
    l.breitensport = istBreitensportwettbewerb(t);
    l.neutralFundstelle = vereinsneutral(t, regeln);
    l.andereVerbaende = vomPraesidiumAusgeschrieben(t, regeln);
    const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart);
    // Zahlen ohne Genehmigung aus der Turnierform (z. B. 8/10/12 für AJS bei WDSF).
    if (const Turnierform *f = w ? w->turnierform(t.turnierform) : nullptr) {
        l.zulaessig = f->wertungsrichterZulaessig;
        l.genehmigungMoeglich = f->wertungsrichterGenehmigungMoeglich;
        l.auslandMindestens = f->wertungsrichterAusland;
    }
    if (w && !w->wertungsrichtereinsatz.trainerFundstelle.empty())
        for (const Meldung &m : t.meldungen)
            if (const Starter *s = startet(m) ? findeStarter(v, m.starterId) : nullptr)
                findeTrainer(v, t, *s, regeln.regeln.fundstellenPraefix + " " + w->wertungsrichtereinsatz.trainerFundstelle, l);
    sammleVereine(v, t, l);
    sammlePersonen(v, t, l);
    return l;
}

// Ein vermerkter Ausfall ohne Ersatz, mit dem allein die Zahl der Wertungsrichter nicht mehr stimmt: ihre Kennungen.
// Leer, wenn schon das Gericht davor nicht passte.
static std::string ausfallErklaertZahl(const Veranstaltung &v, const Turnier &t, int soll)
{
    const std::vector<int> fehlen = ausgefalleneOhneErsatz(t);
    if (fehlen.empty())
        return {};
    Turnier davor = t;
    davor.wertungsrichterIds = t.ablauf.gerichtswechsel.front().vorher;
    for (const Pruefhinweis &h : pruefeWertungsgericht(wertungsgerichtslage(v, davor, soll)))
        if (h.schwere == Pruefhinweis::Schwere::Fehler && h.abweichung)
            return {};
    std::string l;
    for (int id : fehlen)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            l += (l.empty() ? "" : ", ") + w->kennung;
    return l;
}

// --- Abschluss -----------------------------------------------------------------

namespace {

// FNV-1a, auf jedem Rechner gleich.
class Abdruck
{
public:
    void zahl(int x)
    {
        for (int i = 0; i < 4; ++i)
            m_h = (m_h ^ ((static_cast<std::uint32_t>(x) >> (8 * i)) & 0xff)) * 1099511628211ULL;
    }
    void zahlen(std::initializer_list<int> l)
    {
        for (const int x : l)
            zahl(x);
    }
    void text(const std::string &s)
    {
        zahl(static_cast<int>(s.size()));
        for (const char c : s)
            zahl(static_cast<unsigned char>(c));
    }
    void liste(const std::vector<int> &l)
    {
        zahl(static_cast<int>(l.size()));
        for (const int x : l)
            zahl(x);
    }
    void sortiert(std::vector<int> l)
    {
        std::ranges::sort(l);
        liste(l);
    }
    std::string ergebnis() const { return std::to_string(m_h); }

private:
    std::uint64_t m_h = 14695981039346656037ULL;
};

// Kennung des Wertungsrichters bei der WDSF.
int offizieller(const Turnier &t, int wertungsrichterId)
{
    const auto &l = t.wdsfZuordnung.offizielle;
    const auto x = std::ranges::find(l, wertungsrichterId, &WdsfOffizielleneintrag::wertungsrichterId);
    return x == l.end() ? 0 : x->id;
}

void nimmMeldung(Abdruck &h, const Turnier &t, const Meldung &m)
{
    h.zahlen({m.starterId, m.startnummer, static_cast<int>(m.status), m.gesetztFuerRunde, m.wdsfTeilnehmer});
    const bool inRunde = std::ranges::any_of(t.runden, [&](const Runde &r) { return std::ranges::find(r.startnummern, m.startnummer) != r.startnummern.end(); });
    const bool fehlt = m.anwesenheit == Anwesenheit::FehltEntschuldigt || m.anwesenheit == Anwesenheit::FehltUnentschuldigt;
    h.zahl(!inRunde && fehlt ? static_cast<int>(m.anwesenheit) : -1);
}

void nimmRundenkopf(Abdruck &h, const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    h.zahlen({-1, static_cast<int>(r.art), static_cast<int>(r.verfahren), static_cast<int>(r.eingabeart), r.zuQualifizieren});
    h.text(r.bezeichnung);
    const std::vector<std::string> taenze = effektiveTaenze(t, r);
    for (std::size_t k = 0; k < taenze.size(); ++k) {
        h.text(taenze[k]);
        h.zahl(istAjsRunde(r) ? static_cast<int>(ajsTanzart(r, static_cast<int>(k))) : 0);
    }
    for (const int id : effektiveWertungsrichter(t, r))
        h.zahlen({id, offizieller(t, id)});
    for (const int id : ausgefalleneOhneErsatz(t, ri)) // für sie geht „nicht gewertet“ hinaus
        h.zahlen({-2, id, offizieller(t, id)});
    h.liste(r.direktWeiter);
    h.liste(r.kreuzeAusRunden);
    for (const Liftwertung &x : r.lifts) {
        h.zahl(x.startnummer);
        h.text(x.tanz);
        h.zahl(x.wertungsrichterId);
    }
    if (!istAjsRunde(r))
        return;
    h.zahlen({r.schnitt, r.ajs.toleranz, r.ajs.kriterien});
    h.text(r.ajs.regeln.verfahren);
    h.sortiert(r.ajs.ausgefallen);
    for (const std::vector<int> &g : r.ajs.gruppen)
        h.sortiert(g);
}

void nimmWertungen(Abdruck &h, const Turnier &t, const Runde &r)
{
    for (int nr : r.startnummern)
        h.zahl(nr);
    for (const auto &tanz : r.wertungen)
        for (const auto &paar : tanz)
            for (int w : paar)
                h.zahl(w);
    for (int s : r.kreuzsummen)
        h.zahl(s);
    for (const Rundenausfall &a : r.ausfaelle)
        h.zahlen({a.startnummer, a.abTanz, static_cast<int>(a.art), a.entschuldigt});
    for (const AjsEintrag &e : r.ajs.wertungen)
        h.zahlen({e.tanz, e.startnummer, e.wertungsrichterId, e.wert1, e.wert2, e.wert3, e.wert4, e.wert5});
    for (const AjsAbzug &a : r.ajs.abzuege)
        h.zahlen({a.tanz, a.startnummer, a.tausendstel});
    if (std::ranges::any_of(r.ajs.abzuege, [](const AjsAbzug &a) { return a.tausendstel > 0; })) { // gehen mit der Kennung der Chairperson hinaus
        const auto &l = t.wdsfZuordnung.offizielle;
        const auto x = std::ranges::find_if(l, [&](const WdsfOffizielleneintrag &e) { return e.funktionaerId && e.funktionaerId == t.rollen.chairmanId; });
        h.zahlen({-4, x == l.end() ? 0 : x->id});
    }
}

void nimmStichrunde(Abdruck &h, const Stichrunde &s)
{
    h.zahlen({-3, s.nachRunde, static_cast<int>(s.zweck), s.platzVon, s.platzBis});
    h.liste(s.startnummern);
    for (const auto &tanz : s.wertungen)
        for (const auto &paar : tanz)
            h.liste(paar);
    for (const Rundenausfall &a : s.ausfaelle)
        h.zahlen({a.startnummer, a.abTanz, static_cast<int>(a.art)});
}

} // namespace

std::string ergebnisAbdruck(const Turnier &t)
{
    // Alles, was in die Meldung eingeht (planeWdsfUpload); was sie nicht ändert, bleibt draußen, sonst erinnert das Programm grundlos.
    Abdruck h;
    for (const Meldung &m : t.meldungen)
        nimmMeldung(h, t, m);
    h.sortiert(disqualifizierte(t)); // auch aus Vermerken der Runden
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
        nimmRundenkopf(h, t, i);
        nimmWertungen(h, t, t.runden[static_cast<std::size_t>(i)]);
    }
    for (const Stichrunde &s : t.stichrunden)
        if (aendertPlaetze(s))
            nimmStichrunde(h, s);
    return h.ergebnis();
}

void merkeWdsfUpload(Turnier &t, bool vollstaendig)
{
    t.ablauf.wdsfHochgeladen = vollstaendig ? ergebnisAbdruck(t) : std::string("offen");
}

namespace {

class Lagebild
{
public:
    Lagebild(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t), m_regeln(regelnDesTurniers(v, t)) { m_l.regeln = &m_regeln; }

    Abschlusslage schreibe(const Abschlussangaben &a)
    {
        for (int i = 0; i < runden(); ++i)
            m_l.runden.push_back(rundenstand(i));
        zaehleStichrunden();
        m_l.turnierleiterBenannt = m_t.rollen.turnierleiterId != 0;
        m_l.beisitzerBenannt = !m_t.rollen.beisitzerIds.empty();
        m_l.beisitzerIstTurnierleiter = nurTurnierleiterAlsBeisitzer(m_t);
        m_l.chairpersonBenannt = m_t.rollen.chairmanId != 0;
        pruefeGericht(a.sollAnzahlWertungsrichter);
        for (int i = 0; i < runden(); ++i)
            pruefeFeldDanach(i);
        for (const Ausfall &x : m_ausfaelle)
            pruefeVermerk(x);
        findeLiftOhneDisqualifikation();
        schreibeUnterlagen(a);
        return std::move(m_l);
    }

private:
    int runden() const { return static_cast<int>(m_t.runden.size()); }
    const Runde &runde(int ri) const { return m_t.runden[static_cast<std::size_t>(ri)]; }

    Rundenstand rundenstand(int ri) const
    {
        const Runde &r = runde(ri);
        Rundenstand s;
        s.endrunde = istPlatzierungsrunde(r);
        s.bezeichnung = rundenName(m_t, ri);
        if (erfassungsart(r) == Erfassungsart::Kreuze) {
            // Ältere/importierte Runden ohne Zettelvermerk gelten mit Kreuzen als erfasst.
            s.wertungenVollstaendig = kreuzrundeUnvollstaendig(m_t, r).empty()
                                      || (!r.zettelstandBekannt && r.erfassteZettel.empty() && r.eingabeart == Eingabeart::Einzelkreuze
                                          && kreuzeLiegenVor(r));
            s.naechsteRundeFestgelegt = ri + 1 < runden();
            return s;
        }
        // Plätze und AJS: Vollständigkeit und Eingabefehler aus dem Baustein der Runde.
        const Rundenergebnis e = werteRunde(m_t, r);
        s.wertungenVollstaendig = e.vollstaendig;
        s.pruefhinweise = e.fehler;
        // Mit der Kennung des Wertungsrichters statt der Spaltennummer.
        if (const std::string m = zettelmaengelText(m_v, m_t, r); !m.empty() && !e.fehler.empty())
            s.pruefhinweise = {m};
        if (erfassungsart(r) == Erfassungsart::AjsWerte)
            s.naechsteRundeFestgelegt = s.endrunde || ri + 1 < runden();
        return s;
    }

    // Angesetzte Stichrunden (kern/stichrunde.h): offen, solange die Wertung fehlt.
    void zaehleStichrunden()
    {
        for (const Stichrunde &st : m_t.stichrunden) {
            const Stichrundenauswertung sa = werteStichrundeImTurnier(m_t, st, m_regeln);
            if (!sa.auswertbar || (st.zweck == Stichrundenzweck::Meisterschaft && stichrundeUeberholt(m_t, st)))
                ++m_l.stichrundenOffen;
            else if (st.zweck != Stichrundenzweck::PlatzEins && !sa.ergebnis.weiterGeteilt.empty())
                ++m_l.stichrundenWeiterGeteilt;
        }
        if (stichrundeZurMeisterschaft(m_t, m_regeln).moeglich) // F I 6.5.6.1, I 21.3: noch nicht angesetzt
            ++m_l.stichrundenOffen;
    }

    void pruefeGericht(int soll)
    {
        m_l.wertungsgerichtFest = wertungsgerichtGesperrt(m_t);
        const std::string ausfall = m_l.wertungsgerichtFest ? ausfallErklaertZahl(m_v, m_t, soll) : std::string();
        for (const Pruefhinweis &h : pruefeWertungsgericht(wertungsgerichtslage(m_v, m_t, soll))) {
            if (h.schwere != Pruefhinweis::Schwere::Fehler)
                continue;
            if (h.abweichung && !ausfall.empty()) // Weiterwerten nach einem Ausfall ist erlaubt (kern/annahmen.h, F2)
                m_l.wertungsgerichtHinweise.push_back(satz("%1. Grund ist der vermerkte Ausfall (Wertungsrichter %2).", h.text, ausfall));
            else
                m_l.wertungsgerichtFehler.push_back(h.text);
        }
    }

    void pruefeFeldDanach(int ri)
    {
        const Runde &r = runde(ri);
        const bool auswahl = !istPlatzierungsrunde(r); // Schnitt und Stichrunde nur nach Auswahlrunden
        for (const bool gilt : {r.siegerWeiter, auswahl})
            if (gilt && feldNachKorrekturOffen(m_t, ri, m_regeln)) {
                m_l.feldAbweichend.push_back(rundenName(m_t, ri + 1));
                m_l.feldEntscheidet.push_back(rundenName(m_t, ri));
            }
        // C 16.3.2: Entscheidung des Turnierleiters mit Begründung
        // Absolute Wertung: Die Analyse kennt nur erfasste Kreuze; den Schnitt entscheidet dort der AJS-Dialog.
        if (!auswahl || istAjsRunde(r) || !r.schnittBegruendung.empty() || folgtHoffnungsrunde(m_t, ri) || folgtKleinesFinale(m_t, ri))
            return;
        if (const int folge = rundeDerGewaehlten(m_t, ri); folge >= 0 && schnittBrauchtBegruendung(schnittanalyse(m_t, ri, m_regeln), aufsteiger(r, runde(folge))))
            m_l.entscheidungenBegruendet = false;
    }

    static int aufsteiger(const Runde &r, const Runde &naechste)
    {
        int paare = paareOhneNachgerueckte(naechste);
        for (int nr : r.direktWeiter) // gezählt werden die Aufsteiger
            paare -= std::find(naechste.startnummern.begin(), naechste.startnummern.end(), nr) != naechste.startnummern.end();
        return paare;
    }

    void pruefeVermerk(const Ausfall &x)
    {
        if (!pruefeAusfall(x, static_cast<int>(effektiveTaenze(m_t, runde(x.runde)).size())).empty())
            ++m_l.ausfaelleUnvollstaendig;
        if (x.art == Ausfallart::Disqualifikation && x.begruendung.empty())
            ++m_l.disqualifikationenOhneBegruendung;
    }

    // Die Mehrheit erkannte Lift, disqualifiziert wurde nicht: muss vor dem Abschluss auffallen (F I 6.7.2, G I 17.6).
    void findeLiftOhneDisqualifikation()
    {
        const auto disqualifiziert = [&](int nr) {
            return std::any_of(m_ausfaelle.begin(), m_ausfaelle.end(), [nr](const Ausfall &x) { return x.startnummer == nr && x.art == Ausfallart::Disqualifikation; });
        };
        std::vector<int> &l = m_l.liftOhneDisqualifikation;
        const auto merke = [&](int nr) {
            if (!disqualifiziert(nr) && std::find(l.begin(), l.end(), nr) == l.end())
                l.push_back(nr);
        };
        for (const Runde &r : m_t.runden) {
            if (r.lifts.empty())
                continue;
            if (erfassungsart(r) == Erfassungsart::Plaetze)
                for (int nr : werteEndrundeImTurnier(m_t, r).liftMehrheit)
                    merke(nr);
            for (const Liftmehrheit &x : liftMehrheitInKreuzrunde(m_t, r))
                merke(x.startnummer);
        }
    }

    void schreibeUnterlagen(const Abschlussangaben &a)
    {
        const Turnierablauf &x = m_t.ablauf;
        m_l.turnierberichtErstellt = x.berichtErstellt;
        m_l.ergebnislisteErstellt = x.ergebnislisteErstellt;
        m_l.berichtspflichtigeVorfaelleOhneVermerk = 0; // alle Ausfälle stehen automatisch im Bericht
        // Aufstieg ist keine Anforderung mehr (rechnet der Verband nach dem
        // Upload); ist die Berechnung eingeschaltet, muss die Tabelle geladen sein.
        m_l.breitensport = istBreitensportwettbewerb(m_t);
        m_l.aufstiegBerechnet = !a.aufstiegBerechnen || a.aufstiegstabelleGeladen;
        m_l.ersterOrdnung = a.aufstiegBerechnen && !m_l.breitensport;
        m_l.papierhaft = x.papierhaft;
        m_l.unterschriftenTurnierleitung = x.unterschrieben;
        m_l.esvNoetig = !x.papierhaft && meldetAnEsv(m_t);
        m_l.esvErstellt = x.esvErstellt;
        m_l.esvAngenommen = x.esvAngenommen;
        m_l.wdsfUploadVeraltet = !x.wdsfHochgeladen.empty() && x.wdsfHochgeladen != ergebnisAbdruck(m_t);
        m_l.partnermeldungen = partnermeldungenHinweis(m_v, m_t);
        if (!x.papierhaft)
            for (const Turnier *p : partnerturniere(m_v, m_t))
                if (!p->ablauf.esvErstellt && p->ablauf.zustand != Ablaufzustand::Ausgefallen && meldetAnEsv(*p))
                    m_l.esvPartnerOffen.push_back({p->id, titelOderArt(*p)});
        m_l.wertungszettelZurEinsendung = x.zettelZurEinsendung;
        m_l.datensicherung = a.datensicherung;
    }

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
    const std::vector<Ausfall> m_ausfaelle = alleAusfaelle(m_t);
    Abschlusslage m_l;
};

} // namespace

Abschlusslage abschlusslageImTurnier(const Veranstaltung &v, const Turnier &t, const Abschlussangaben &a)
{
    return Lagebild(v, t).schreibe(a);
}

// Die Kreuze bleiben, wie sie sind (Annahme F6); die Pflicht zur Disqualifikation gilt in jeder Runde.
std::vector<Liftmehrheit> liftMehrheitInKreuzrunde(const Turnier &t, const Runde &r)
{
    std::vector<Liftmehrheit> l;
    if (r.lifts.empty() || r.einzelvortrag || !ablauf_intern::istKreuzrunde(r))
        return l;
    const std::vector<int> &gericht = effektiveWertungsrichter(t, r);
    for (const Liftwertung &x : r.lifts) {
        const auto gleich = [&x](const Liftmehrheit &y) { return y.startnummer == x.startnummer && y.tanz == x.tanz; };
        if (std::any_of(l.begin(), l.end(), gleich))
            continue;
        const auto stimmen = std::count_if(gericht.begin(), gericht.end(), [&](int wr) {
            return std::any_of(r.lifts.begin(), r.lifts.end(), [&](const Liftwertung &y) {
                return y.wertungsrichterId == wr && y.startnummer == x.startnummer && y.tanz == x.tanz;
            });
        });
        if (2 * stimmen > std::ssize(gericht))
            l.push_back({x.startnummer, x.tanz});
    }
    return l;
}

std::vector<std::string> offenePunkteImTurnier(const Veranstaltung &v, const Turnier &t, const Abschlussangaben &a)
{
    // Ein früher gesetzter Haken (Turnierablauf::bestaetigtePunkte) erledigt
    // keinen Punkt mehr; Abschluss trotz offener Punkte nur mit Begründung
    // (schliesseTurnierTrotzdemAb).
    return offenePunkteZumAbschluss(abschlusslageImTurnier(v, t, a));
}

// --- TSO 2027: Schrittbegrenzung, Leitung, Pause ------------------------------

void setzeSchrittvermerk(Runde &r, int startnummer, bool disqualifikation)
{
    entferneSchrittvermerk(r, startnummer);
    r.schrittvermerke.push_back({startnummer, disqualifikation});
}

void entferneSchrittvermerk(Runde &r, int startnummer)
{
    auto &v = r.schrittvermerke;
    v.erase(std::remove_if(v.begin(), v.end(), [&](const Schrittvermerk &x) { return x.startnummer == startnummer; }),
            v.end());
}

static bool disqualifiziertIn(const Runde &r, int nr)
{
    return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(),
                       [nr](const Rundenausfall &a) { return a.startnummer == nr && a.art == Ausfallart::Disqualifikation; })
           || std::any_of(r.trickvermerke.begin(), r.trickvermerke.end(), // Trickbegrenzung: gewöhnliche Disqualifikation
                          [nr](const Trickvermerk &x) { return x.startnummer == nr && x.disqualifikation; });
}

int verwarnungDisqualifikationImTurnier(const Turnier &t, int nr)
{
    bool verwarnt = false, dqSchritt = false, dq = false;
    for (const Runde &r : t.runden) {
        for (const Schrittvermerk &x : r.schrittvermerke)
            if (x.startnummer == nr)
                (x.disqualifikation ? dqSchritt : verwarnt) = true;
        dq = dq || disqualifiziertIn(r, nr);
    }
    return dqSchritt ? 2 : dq ? 3 : verwarnt ? 1 : 0;
}

std::string schrittverwarnungVorhanden(const Veranstaltung &v, const Turnier &t, int startnummer, int ohneRunde)
{
    const auto verwarnt = [](const Runde &r, int nr) {
        return std::any_of(r.schrittvermerke.begin(), r.schrittvermerke.end(),
                           [nr](const Schrittvermerk &x) { return x.startnummer == nr && !x.disqualifikation; });
    };
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        if (static_cast<int>(i) != ohneRunde && verwarnt(t.runden[i], startnummer))
            return rundenName(t, static_cast<int>(i));
    int starterId = 0;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == startnummer)
            starterId = m.starterId;
    if (starterId == 0)
        return {};
    for (const Turnier &x : v.turniere) {
        if (x.id == t.id || x.turnierart != t.turnierart)
            continue;
        const Meldung *m = meldungVon(x, starterId);
        if (m && std::any_of(x.runden.begin(), x.runden.end(), [&](const Runde &r) { return verwarnt(r, m->startnummer); }))
            return x.titel.empty() ? artzusatz(x, " ") + x.startgruppe + " " + x.startklasse + " " + artImNamen(x) : x.titel;
    }
    if (const Starter *s = findeStarter(v, starterId))
        for (const Startbuchstand &b : s->startbuch)
            if (b.verwarnungSchritt && b.turnierart == t.turnierart)
                return satz("Startliste der ESV");
    return {};
}

bool schrittkontrolleMoeglich(int paareErsteRunde, bool generalLook)
{
    return paareErsteRunde > 6 || generalLook;
}

std::vector<Schritthinweis> schritthinweise(const Turnier &t, const Regelwerk &regeln)
{
    using S = Pruefhinweis::Schwere;
    using A = Schritthinweis::Art;
    std::vector<Schritthinweis> h;
    std::map<int, int> verwarnungen;
    std::set<int> disqualifiziert;
    for (std::size_t i = 0; i < t.runden.size(); ++i) {
        const Runde &r = t.runden[i];
        std::set<int> gesehen;
        for (const Schrittvermerk &x : r.schrittvermerke) {
            if (!gesehen.insert(x.startnummer).second)
                h.push_back({A::MehrereVermerke, S::Fehler, x.startnummer, static_cast<int>(i), {}});
            if (x.disqualifikation)
                disqualifiziert.insert(x.startnummer);
            else
                ++verwarnungen[x.startnummer];
        }
        if (!r.schrittvermerke.empty() && i == 0 && istPlatzierungsrunde(r))
            h.push_back({A::OhneVorrunde, S::Fehler, 0, -1, {}});
    }
    for (const auto &[nr, n] : verwarnungen)
        if (n >= 2 && !disqualifiziert.count(nr))
            h.push_back({A::ZweiteVerwarnung, S::Warnung, nr, -1,
                         tsoFundstelle(regeln, Fundstelle::ZweiteVerwarnungSchritt)});
    return h;
}

std::vector<Pruefhinweis> pruefeSchrittbegrenzung(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<Pruefhinweis> h;
    for (const Schritthinweis &x : schritthinweise(t, regeln)) {
        switch (x.art) {
        case Schritthinweis::Art::MehrereVermerke:
            h.push_back({x.schwere, satz("Startnummer %1: mehr als ein Schrittvermerk in %2 (je Runde höchstens einer)",
                                         x.startnummer, rundenName(t, x.rundenIndex))});
            break;
        case Schritthinweis::Art::OhneVorrunde:
            h.push_back({x.schwere, satz("Schrittvermerk ohne vorausgehende Vorrunde oder General Look: eine Schrittkontrolle "
                                         "ist dann nicht vorgesehen (TSO F I 10.1.4)")});
            break;
        case Schritthinweis::Art::ZweiteVerwarnung:
            h.push_back({x.schwere, satz("Startnummer %1: zweite Verwarnung wegen Schrittbegrenzung im selben Turnier – nach %2 "
                                         "ist das Paar zu disqualifizieren",
                                         x.startnummer, x.fundstelle)});
            break;
        }
    }
    return h;
}

bool turnierHatBegonnen(const Turnier &t)
{
    if (t.runden.empty())
        return false;
    if (t.ablauf.schritt == Ablaufschritt::Wertung || t.ablauf.schritt == Ablaufschritt::Qualifikation
        || t.ablauf.schritt == Ablaufschritt::Endrundenergebnis || t.ablauf.schritt == Ablaufschritt::Turnierende
        || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return true;
    for (const Runde &r : t.runden) {
        if (rundeGewertet(r))
            return true;
    }
    return false;
}

std::vector<Pruefhinweis> pruefeLeitungswechsel(const Rollen &vorher, const Rollen &nachher, bool begonnen, Verband verband)
{
    std::vector<Pruefhinweis> h;
    if (!begonnen)
        return h;
    if (verband == Verband::TAF) { // Das Reglement verbietet den Wechsel nicht; festgehalten wird er trotzdem.
        if (vorher.turnierleiterId != 0 && vorher.turnierleiterId != nachher.turnierleiterId)
            h.push_back({Pruefhinweis::Schwere::Warnung, satz("Supervisor nach Turnierbeginn geändert – der Wechsel wird im Turnierbericht vermerkt")});
        return h;
    }
    if (vorher.turnierleiterId != 0 && vorher.turnierleiterId != nachher.turnierleiterId)
        h.push_back({Pruefhinweis::Schwere::Fehler, satz("Turnierleiter nach Turnierbeginn geändert – während des Turniers einer "
                                                         "Startklasse nicht zulässig (TSO D 2.2)")});
    std::vector<int> a = vorher.beisitzerIds, b = nachher.beisitzerIds;
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    if (!a.empty() && a != b)
        h.push_back({Pruefhinweis::Schwere::Fehler, satz("Beisitzer nach Turnierbeginn geändert – während des Turniers einer "
                                                         "Startklasse nicht zulässig (TSO D 2.2)")});
    // D 2.2 nennt die Chairperson nicht. Ohne Vermerk ließe sich aber ihre Entscheidung über einen Ersatz spurlos umgehen.
    if (vorher.chairmanId != 0 && vorher.chairmanId != nachher.chairmanId)
        h.push_back({Pruefhinweis::Schwere::Warnung, satz("Chairperson nach Turnierbeginn geändert – der Wechsel wird im Turnierbericht vermerkt")});
    return h;
}

bool vomDtvVergeben(const std::string &turnierform)
{
    return turnierform == "DM" || turnierform == "DC" || turnierform == "RLT";
}

bool vomPraesidiumAusgeschrieben(const Turnier &t, const Regelwerk &regeln)
{
    if (verbandDesTurniers(t) == Verband::WDSF || istBreitensportwettbewerb(t))
        return false;
    if (vomDtvVergeben(t.turnierform))
        return true;
    const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart);
    const Turnierform *f = w ? w->turnierform(t.turnierform) : nullptr;
    return f && f->praesidium
           && (f->praesidiumKlassen.empty()
               || std::find(f->praesidiumKlassen.begin(), f->praesidiumKlassen.end(), t.startklasse) != f->praesidiumKlassen.end());
}

bool istGeneralLook(const Runde &r)
{
    return r.art == Rundenart::Vorrunde && r.zuQualifizieren == 0 && !r.startnummern.empty()
           && r.startnummern.size() <= 6;
}

Pausenvorgabe pausenvorgabe(const Turnier &t, int ri, const Regelwerk &regeln)
{
    GeplanteRunde r;
    r.generalLook = ri >= 0 && ri < static_cast<int>(t.runden.size()) && istGeneralLook(t.runden[static_cast<std::size_t>(ri)]);
    const auto danach = static_cast<std::size_t>(ri + 1);
    return pausenvorgabe(t, r, regeln, ri >= 0 && danach < t.runden.size() ? std::optional(t.runden[danach].art) : std::nullopt);
}

namespace {
// Fundstelle, wenn die WDSF vor der nächsten Runde 30 statt 20 Minuten verlangt; sonst leer.
std::string langePauseWdsf(const Turnier &t, std::optional<Rundenart> naechste)
{
    if (t.wettbewerbsart == "ShowDance") // zwischen allen Runden
        return "WDSF CR H.17.5";
    if (!naechste || phasentypDerArt(*naechste) != Phasentyp::Platzierung)
        return {};
    const std::string form = wdsfGrundform(t.turnierform);
    if ((t.wettbewerbsart.starts_with("Caribbean") || t.wettbewerbsart.starts_with("Rueda")) // auch die Cups
        && (form == "WDSF WM" || form == "WDSF KM" || form == "WDSF World Cup" || form == "WDSF Continental Cup"))
        return "WDSF Caribbean Rules 1.77";
    if (form != "WDSF WM" && form != "WDSF KM" && form != "WDSF Grand Slam" && t.turnierform != "WDSF PD Super Grand Prix")
        return {};
    return t.turnierform.starts_with("WDSF PD ") ? "WDSF PD Rules PD-E.7.1" : "WDSF CR E.9.1";
}
} // namespace

Pausenvorgabe pausenvorgabe(const Turnier &t, const GeplanteRunde &runde, const Regelwerk &regeln, std::optional<Rundenart> naechste)
{
    const Pausenregeln &p = regeln.regeln.pausen;
    if (regeln.fehlt)
        return {};
    if (p.nachGeneralLook > 0 && runde.generalLook)
        return {p.nachGeneralLook, true, true};
    const bool pflicht = p.pflicht == "alle"
                         || std::find(p.pflichtFormen.begin(), p.pflichtFormen.end(), t.turnierform) != p.pflichtFormen.end();
    if (p.minuten > 0 && p.minuten < 30)
        if (std::string f = langePauseWdsf(t, naechste); !f.empty())
            return {30, pflicht, false, std::move(f)};
    return {p.minuten, pflicht};
}

} // namespace tz

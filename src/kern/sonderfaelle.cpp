#include "sonderfaelle.h"
#include "kern/satz.h"

#include "kern/aufstellung.h"
#include "kern/fundstellen.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>

namespace tz {

namespace {

std::string zahl(int n)
{
    return std::to_string(n);
}

Pruefhinweis fehler(std::string t)
{
    return {Pruefhinweis::Schwere::Fehler, std::move(t)};
}

Pruefhinweis warnung(std::string t)
{
    return {Pruefhinweis::Schwere::Warnung, std::move(t)};
}

} // namespace

void trageAusfallInKreuzrundeEin(Kreuzwertungen &w, int starter, int abTanz)
{
    if (starter < 0)
        return;
    for (std::size_t t = static_cast<std::size_t>(std::max(0, abTanz)); t < w.size(); ++t)
        if (static_cast<std::size_t>(starter) < w[t].size())
            for (int &k : w[t][static_cast<std::size_t>(starter)])
                k = 0;
}

void trageAusfallInEndrundeEin(std::vector<TanzWertungen> &w, int starter, int abTanz)
{
    if (starter < 0)
        return;
    for (std::size_t t = static_cast<std::size_t>(std::max(0, abTanz)); t < w.size(); ++t) {
        const int n = static_cast<int>(w[t].size());
        if (starter < n)
            for (int &p : w[t][static_cast<std::size_t>(starter)])
                p = n;
    }
}

Platzmaengel pruefePlaetze(const std::vector<int> &plaetze)
{
    Platzmaengel m;
    m.paare = static_cast<int>(plaetze.size());
    std::map<int, int> anzahl;
    for (int p : plaetze) {
        if (p < 1 || p > m.paare)
            m.ausserhalb.push_back(p);
        else
            ++anzahl[p];
    }
    for (int p = 1; p <= m.paare; ++p) {
        if (anzahl[p] == 0)
            m.fehlt.push_back(p);
        else if (anzahl[p] > 1)
            m.doppelt.push_back(p);
    }
    return m;
}

std::string platzmaengelText(const Platzmaengel &m)
{
    if (m.leer())
        return {};
    auto liste = [](const std::vector<int> &l) {
        std::string s;
        for (int p : l)
            s += (s.empty() ? "" : ", ") + zahl(p);
        return s;
    };
    // Ein Platz außerhalb oder doppelt lässt immer einen anderen fehlen.
    if (m.ausserhalb.empty())
        return satz("Platz %1 doppelt, Platz %2 fehlt", liste(m.doppelt), liste(m.fehlt));
    if (m.doppelt.empty())
        return satz("Platz %1 außerhalb 1..%2, Platz %3 fehlt", liste(m.ausserhalb), m.paare, liste(m.fehlt));
    return satz("Platz %1 außerhalb 1..%2, Platz %3 doppelt, Platz %4 fehlt", liste(m.ausserhalb), m.paare, liste(m.doppelt),
                liste(m.fehlt));
}

namespace {

// Ein Wertungsrichter in einem Tanz. `aus`, `lift`: diese Starter brauchen die schlechteste Wertung, die übrigen die Plätze davor.
void pruefeSpalte(const TanzWertungen &tanz, std::size_t j, const std::set<int> &aus, const std::set<int> &lift, const std::string &ort,
                  std::vector<std::string> &h)
{
    const int n = static_cast<int>(tanz.size());
    std::vector<int> plaetze;
    for (int s = 0; s < n; ++s) {
        const auto &zeile = tanz[static_cast<std::size_t>(s)];
        const int p = j < zeile.size() ? zeile[j] : 0;
        const bool ausgefallen = aus.count(s) > 0;
        if (!ausgefallen && !lift.count(s))
            plaetze.push_back(p);
        else if (p != n)
            h.push_back(ort
                        + satz("%1 (Starter %2) braucht die schlechteste Wertung %3 (TSO %4)",
                               (ausgefallen ? satz("ausgefallenes Paar") : satz("Paar mit Lift")), zahl(s + 1),
                               zahl(n), (ausgefallen ? "F I 6.7.5" : "F I 6.7.2")));
    }
    const Platzmaengel m = pruefePlaetze(plaetze);
    for (int p : m.ausserhalb)
        h.push_back(ort + satz("Platz %1 außerhalb 1..%2", zahl(p), zahl(m.paare)));
    for (int p = 1; p <= m.paare; ++p) {
        if (std::count(m.fehlt.begin(), m.fehlt.end(), p))
            h.push_back(ort + satz("Platz %1 fehlt", zahl(p)));
        else if (std::count(m.doppelt.begin(), m.doppelt.end(), p))
            h.push_back(ort + satz("Platz %1 doppelt", zahl(p)));
    }
}

} // namespace

std::vector<std::string> pruefeEndrundeMitAusfaellen(const std::vector<TanzWertungen> &w,
                                                     const std::vector<Endrundenausfall> &ausfaelle,
                                                     const std::vector<Endrundenlift> &lifts,
                                                     const std::vector<std::string> &taenze)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t) {
        const int n = static_cast<int>(w[t].size());
        std::set<int> aus;
        for (const auto &a : ausfaelle)
            if (a.abTanz <= static_cast<int>(t) && a.starter >= 0 && a.starter < n)
                aus.insert(a.starter);
        std::size_t wr = 0;
        for (const auto &zeile : w[t])
            wr = std::max(wr, zeile.size());
        for (std::size_t j = 0; j < wr; ++j) {
            std::set<int> lift;
            for (const auto &l : lifts)
                if (l.tanz == static_cast<int>(t) && l.wertungsrichter == static_cast<int>(j))
                    lift.insert(l.starter);
            pruefeSpalte(w[t], j, aus, lift, satz("%1, WR %2: ", t < taenze.size() ? taenze[t] : satz("Tanz %1", t + 1), j + 1), h);
        }
    }
    return h;
}

std::string ergebnisvermerk(const Ausfall &a, const std::vector<std::string> &taenze)
{
    std::string art;
    switch (a.art) {
    case Ausfallart::NichtAngetreten:
        art = a.entschuldigt ? "Nicht angetreten (entschuldigt)" : "Nicht angetreten";
        break;
    case Ausfallart::Aufgabe:
        art = "Aufgabe";
        break;
    case Ausfallart::Verletzung:
        art = "Aufgabe (Verletzung)";
        break;
    case Ausfallart::Disqualifikation:
        return "Disqualifiziert (Status D) nach Runde " + zahl(a.runde + 1);
    }
    if (a.abTanz <= 0)
        return satz("%1 zu Runde %2", art, zahl(a.runde + 1));
    std::string s = satz("%1 ab Tanz %2", art, zahl(a.abTanz + 1));
    if (a.abTanz < static_cast<int>(taenze.size()))
        s += " (" + taenze[static_cast<std::size_t>(a.abTanz)] + ")";
    return satz("%1 in Runde %2", s, zahl(a.runde + 1));
}

bool gehoertInTurnierbericht(const Ausfall &a)
{
    switch (a.art) {
    case Ausfallart::Disqualifikation:
        return true; // C 19.2
    case Ausfallart::NichtAngetreten:
        return !a.entschuldigt; // C 12.5 Verstoß → C 16.3.2
    case Ausfallart::Aufgabe:
    case Ausfallart::Verletzung:
        return true; // besonderes Vorkommnis (Annahme, C 16.3.2)
    }
    return true;
}

std::vector<std::string> pruefeAusfall(const Ausfall &a, int taenzeDerRunde)
{
    std::vector<std::string> h;
    if (a.startnummer <= 0)
        h.push_back(satz("Startnummer fehlt"));
    if (a.runde < 0)
        h.push_back(satz("Runde fehlt"));
    if (a.abTanz < 0 || (taenzeDerRunde > 0 && a.abTanz >= taenzeDerRunde + (a.art == Ausfallart::Disqualifikation ? 1 : 0))) // DQ auch nach allen Tänzen
        h.push_back(satz("Tanz %1 gibt es in der Runde nicht", zahl(a.abTanz + 1)));
    if (a.art == Ausfallart::Disqualifikation && a.begruendung.empty())
        h.push_back(satz("Disqualifikation ohne Begründung (TSO C 19.2)"));
    return h;
}

bool liftMehrheit(const std::vector<bool> &l)
{
    const auto ja = std::count(l.begin(), l.end(), true);
    return !l.empty() && 2 * ja > static_cast<long>(l.size());
}

int ersetzeLiftInEndrunde(std::vector<TanzWertungen> &w)
{
    int ersetzt = 0;
    for (auto &tanz : w) {
        const int n = static_cast<int>(tanz.size());
        for (auto &zeile : tanz)
            for (int &p : zeile)
                if (p == kLift) {
                    p = n;
                    ++ersetzt;
                }
    }
    return ersetzt;
}

// Vereinsname ohne Groß/klein, Satzzeichen, Leerzeichen, Umlautschreibweise und „e. V.“ am Ende.
static std::string vereinsform(const std::string &name)
{
    std::string text = name;
    for (std::size_t p; (p = text.find("\u00a0")) != std::string::npos;) // geschütztes Leerzeichen
        text.replace(p, 2, " ");
    for (char &c : text)
        if (static_cast<unsigned char>(c) < 0x80 && !std::isalnum(static_cast<unsigned char>(c)))
            c = ' ';
    text = din5007(text);
    for (const char *umlaut : {"ae", "oe", "ue"})
        for (std::size_t p = text.find(umlaut); p != std::string::npos; p = text.find(umlaut, p + 1))
            text.erase(p + 1, 1);
    std::vector<std::string> worte;
    std::istringstream strom(text);
    for (std::string w; strom >> w;)
        worte.push_back(w);
    if (worte.size() > 1 && worte.back() == "ev")
        worte.pop_back();
    else if (worte.size() > 2 && worte.back() == "v" && worte[worte.size() - 2] == "e")
        worte.resize(worte.size() - 2);
    std::string r;
    for (const std::string &w : worte)
        r += w;
    return r;
}

bool vereinAehnlich(const Verein &a, const Verein &b)
{
    if (a.name == b.name || a.name.empty() || b.name.empty() || (!a.ltv.empty() && !b.ltv.empty() && a.ltv != b.ltv))
        return false;
    const std::string x = vereinsform(a.name);
    return !x.empty() && x == vereinsform(b.name);
}

namespace {

// Vereine, die sich nur in der Schreibweise unterscheiden.
struct Vereinsgruppe {
    std::vector<Verein> vereine; // je Schreibweise einer
    std::map<std::string, int> richter;
    std::set<std::string> startet;
    int anzahl = 0;

    bool enthaelt(const std::string &name) const
    {
        return std::any_of(vereine.begin(), vereine.end(), [&](const Verein &x) { return x.name == name; });
    }
    bool passt(const Verein &v) const
    {
        return std::any_of(vereine.begin(), vereine.end(), [&](const Verein &x) { return x.name == v.name || vereinAehnlich(x, v); });
    }
};

std::vector<Vereinsgruppe> vereinsgruppen(const Wertungsgerichtslage &lage)
{
    std::vector<Vereinsgruppe> gruppen;
    const auto gruppe = [&gruppen](const Verein &v) {
        return std::find_if(gruppen.begin(), gruppen.end(), [&](const Vereinsgruppe &g) { return g.passt(v); });
    };
    for (const WrEintrag &w : lage.wertungsrichter) {
        if (w.verein.empty())
            continue;
        auto g = gruppe({w.verein, w.ltv, {}});
        if (g == gruppen.end())
            g = gruppen.insert(gruppen.end(), Vereinsgruppe{});
        if (!g->enthaelt(w.verein))
            g->vereine.push_back({w.verein, w.ltv, {}});
        ++g->richter[w.verein];
        ++g->anzahl;
    }
    for (const Verein &v : lage.startervereine)
        if (const auto g = gruppe(v); g != gruppen.end()) { // nur Vereine, aus denen jemand wertet
            if (!g->enthaelt(v.name))
                g->vereine.push_back(v);
            g->startet.insert(v.name);
        }
    return gruppen;
}

// Vereine in ähnlicher Schreibweise, die zusammengezählt gegen D 8.3.3 oder G I 11.13.2 verstießen,
// je Verein eine Aufzählung. Was schon mit gleicher Schreibweise ein Verstoß ist, fehlt hier.
std::vector<std::string> aehnlicheVereine(const Wertungsgerichtslage &lage, bool mehrereDoppelt)
{
    const std::vector<Vereinsgruppe> gruppen = vereinsgruppen(lage);
    const auto n = lage.wertungsrichter.size();
    const bool neutral = !lage.neutralFundstelle.empty();
    const auto verstoss = [&](int anzahl, bool startet) {
        return (neutral && startet) || anzahl > 2 || (anzahl == 2 && (n < 5 || startet));
    };
    const auto doppelte = std::count_if(gruppen.begin(), gruppen.end(), [](const Vereinsgruppe &g) { return g.anzahl == 2; });
    std::vector<std::string> l;
    for (const Vereinsgruppe &g : gruppen) {
        if (g.vereine.size() < 2
            || std::any_of(g.richter.begin(), g.richter.end(), [&](const auto &x) { return verstoss(x.second, g.startet.contains(x.first)); }))
            continue;
        if (!verstoss(g.anzahl, !g.startet.empty()) && !(g.richter.size() > 1 && g.anzahl == 2 && doppelte > 1 && !mehrereDoppelt))
            continue;
        std::string namen;
        for (const Verein &v : g.vereine)
            namen += (namen.empty() ? "„" : ", „") + v.name + "“";
        l.push_back(namen);
    }
    return l;
}

} // namespace

namespace {

class Gerichtspruefung
{
public:
    explicit Gerichtspruefung(const Wertungsgerichtslage &lage)
        : m_lage(lage), m_n(static_cast<int>(lage.wertungsrichter.size())), m_tso(!lage.wdsf && !lage.taf && !lage.breitensport),
          m_ohneGenehmigung(std::find(lage.zulaessig.begin(), lage.zulaessig.end(), m_n) != lage.zulaessig.end())
    {
    }

    std::vector<Pruefhinweis> pruefe()
    {
        pruefeMindestzahl();
        pruefeGeradeZahl();
        if (m_lage.sollAnzahl > 0 && !m_ohneGenehmigung)
            pruefeSollzahl();
        pruefeKennungen();
        // Die WDSF kennt keine Vereinsregel, dort steht oft das Land als Verein.
        if (m_lage.wdsf || m_lage.taf) // TAF: Das Reglement nennt Familie und Lebenspartner (H.1), nicht den Verein
            return std::move(m_h);
        if (m_lage.andereVerbaende)
            pruefeVerbaende();
        if (m_lage.auslandMindestens > 0 && m_n > 0)
            pruefeAusland();
        if (!m_lage.neutralFundstelle.empty())
            for (const auto &w : m_lage.wertungsrichter)
                if (startet(w.verein))
                    verstoss(fehler(satz("Wertungsrichter %1 hat die Lizenz für %2; dieser Verein nimmt teil (%3)", w.kennung, w.verein, m_lage.neutralFundstelle)));
        for (const auto &x : m_lage.trainer)
            verstoss(warnung(satz("Wertungsrichter %1 ist in den Stammdaten Trainer von %2 und darf dort nicht werten (%3)", x.kennung, x.team, x.fundstelle)));
        pruefeVereine();
        return std::move(m_h);
    }

private:
    void abweichung(Pruefhinweis p)
    {
        p.abweichung = true;
        m_h.push_back(std::move(p));
    }

    // Verstöße zur Befangenheit stehen auch dann im Turnierbericht, wenn später jemand ersetzt wird.
    void verstoss(Pruefhinweis p)
    {
        p.vermerk = true;
        m_h.push_back(std::move(p));
    }

    bool startet(const std::string &verein) const
    {
        return std::find(m_lage.vereineDerStarter.begin(), m_lage.vereineDerStarter.end(), verein) != m_lage.vereineDerStarter.end();
    }

    void pruefeMindestzahl()
    {
        if (m_n >= 3)
            return;
        m_h.push_back(fehler(
            !m_tso || m_lage.geradeVorgesehen
                ? satz("Es braucht mindestens drei Wertungsrichter.")
                : satz("Mindestens drei Wertungsrichter (TSO D 8.1.5/8.1.8: kleinste vorgesehene Zahl)")));
        m_h.back().zahl = true;
    }

    // Eine gerade Zahl, die die Regeldatei für die Turnierform ausdrücklich
    // zulässt (WDSF: 8/10/12 für die absolute Wertung), ist kein Fehler, ebenso
    // wenig bei Formationen und absoluter Wertung (zwei gleich große Gruppen).
    void pruefeGeradeZahl()
    {
        if (m_n % 2 != 0 || m_n == 0 || m_ohneGenehmigung || m_lage.geradeVorgesehen)
            return;
        if (m_lage.breitensport)
            abweichung(warnung(satz("Gerade Zahl von Wertungsrichtern (%1): Mehrheiten können unentschieden bleiben", zahl(m_n))));
        else if (m_lage.taf)
            abweichung(warnung(satz("Gerade Zahl von Wertungsrichtern (%1); vorgesehen ist eine ungerade (TAF-Reglement H.11)", zahl(m_n))));
        else
            abweichung(fehler(m_lage.wdsf ? satz("Gerade Zahl von Wertungsrichtern (%1): Mehrheiten können unentschieden bleiben", zahl(m_n))
                                          : satz("Gerade Zahl von Wertungsrichtern (%1); vorgesehen sind nur ungerade Zahlen (TSO D 8.1.1 "
                                                 "bis 8.1.5, 8.1.8)",
                                                 zahl(m_n))));
    }

    void pruefeSollzahl()
    {
        const std::string soll = zahl(m_lage.sollAnzahl);
        const bool weniger = m_n >= 3 && m_n < m_lage.sollAnzahl;
        if (m_lage.taf && weniger)
            abweichung(warnung(satz("Nur %1 Wertungsrichter, vorgesehen sind %2. Über weniger entscheidet TAF (H.11).", zahl(m_n), soll)));
        if (!m_tso)
            return;
        const bool nieGenehmigt = !m_lage.genehmigungMoeglich && !m_lage.zulaessig.empty(); // dann sagt es pruefeWertungsrichterzahl
        if (weniger && !nieGenehmigt && !m_lage.abweichungGenehmigt)
            abweichung(warnung(satz("Weniger Wertungsrichter (%1) als für die Turnierform vorgesehen (%2); nur mit Genehmigung "
                                    "nach TSO D 8.1.8, im Turnierbericht vermerken",
                                    zahl(m_n), soll)));
        if (m_n <= m_lage.sollAnzahl)
            return;
        abweichung(warnung(
            nieGenehmigt ? satz("Mehr Wertungsrichter (%1) als vorgesehen (%2); zulässig nur nach D 8.1.7", zahl(m_n), soll)
                         : satz("Mehr Wertungsrichter (%1) als vorgesehen (%2); zulässig nur nach D 8.1.7 oder mit Genehmigung D 8.1.8",
                                zahl(m_n), soll)));
        m_h.back().vermerk = m_n % 2 != 0 || m_lage.geradeVorgesehen; // die gerade Zahl steht schon als Fehler da
    }

    void pruefeKennungen()
    {
        std::set<std::string> kennungen;
        for (const auto &w : m_lage.wertungsrichter) {
            if (w.kennung.empty())
                m_h.push_back(fehler(satz("Wertungsrichter ohne Kennung")));
            else if (!kennungen.insert(w.kennung).second)
                m_h.push_back(fehler(satz("Kennung %1 doppelt", w.kennung)));
            const auto &aktiv = m_lage.personenAktivAmTag;
            if (!w.person.empty() && std::find(aktiv.begin(), aktiv.end(), w.person) != aktiv.end())
                meldeTanzend(w.kennung);
        }
    }

    void meldeTanzend(const std::string &kennung)
    {
        m_h.push_back(m_lage.wdsf ? warnung(satz("Wertungsrichter %1 tanzt am selben Tag selbst: Befangenheit prüfen (WDSF Competition Rules C.4.5)", kennung))
                      : !m_tso    ? warnung(satz("Wertungsrichter %1 tanzt am selben Tag selbst.", kennung)) // TAF: H.1 lässt es zu
                                  : fehler(satz("Wertungsrichter %1 tanzt am selben Tag aktiv (TSO D 11.10)", kennung)));
        m_h.back().vermerk = m_tso;
    }

    void pruefeVerbaende()
    {
        std::map<std::string, std::string> jeLtv; // LTV → Kennungen
        std::map<std::string, int> anzahl;
        for (const auto &w : m_lage.wertungsrichter)
            if (!w.ltv.empty()) {
                jeLtv[w.ltv] += (jeLtv[w.ltv].empty() ? "" : ", ") + w.kennung;
                ++anzahl[w.ltv];
            }
        for (const auto &[ltv, wer] : jeLtv)
            if (anzahl[ltv] > 1)
                verstoss(warnung(satz("Wertungsrichter %1 kommen alle aus dem Landesverband %2; hier muss jeder aus einem anderen kommen "
                                      "(TSO D 8.3.1)", wer, ltv)));
    }

    void pruefeAusland()
    {
        int ausland = 0;
        std::string unbekannt;
        for (const auto &w : m_lage.wertungsrichter)
            if (w.nation.empty() && w.ltv.empty())
                unbekannt += (unbekannt.empty() ? "" : ", ") + w.kennung;
            else
                ausland += !w.nation.empty() && !istDeutschland(w.nation);
        if (ausland < m_lage.auslandMindestens)
            verstoss(warnung(
                unbekannt.empty()
                    ? satz("Ausländische Wertungsrichter: %1, vorgeschrieben sind mindestens %2 (TSO D 8.1.4.1).", ausland, m_lage.auslandMindestens)
                    : satz("Ausländische Wertungsrichter: %1, vorgeschrieben sind mindestens %2 (TSO D 8.1.4.1). Ohne Angabe der Nation: %3.",
                           ausland, m_lage.auslandMindestens, unbekannt)));
    }

    // D 8.3.3: ab fünf Wertungsrichtern genau einmal zwei eines Vereins, wenn
    // kein Paar dieses Vereins startet; sonst je Verein höchstens einer.
    void pruefeVereine()
    {
        std::map<std::string, int> jeVerein;
        for (const auto &w : m_lage.wertungsrichter)
            if (!w.verein.empty())
                ++jeVerein[w.verein];
        std::erase_if(jeVerein, [](const auto &x) { return x.second < 2; });
        if (m_lage.breitensport) {
            for (const auto &[verein, anzahl] : jeVerein)
                m_h.push_back(warnung(satz("%1 Wertungsrichter aus %2.", zahl(anzahl), verein)));
            return;
        }
        int doppelte = 0;
        for (const auto &[verein, anzahl] : jeVerein) {
            if (anzahl > 2 || m_n < 5) {
                verstoss(fehler(satz("%1 Wertungsrichter aus %2 (TSO D 8.3.3)", zahl(anzahl), verein)));
                continue;
            }
            ++doppelte;
            if (m_lage.neutralFundstelle.empty() && startet(verein))
                verstoss(
                    fehler(satz("Zwei Wertungsrichter aus %1, obwohl ein Paar dieses Vereins startet (TSO D 8.3.3)", verein)));
        }
        if (doppelte > 1)
            verstoss(fehler(satz("Mehr als einmal zwei Wertungsrichter eines Vereins (TSO D 8.3.3)")));
        for (const std::string &namen : aehnlicheVereine(m_lage, doppelte > 1))
            m_h.push_back(warnung(satz("Vereine in ähnlicher Schreibweise: %1. Ist es derselbe Verein, passt das Wertungsgericht nicht zur Regel (%2).", namen,
                                       m_lage.neutralFundstelle.empty() ? std::string("TSO D 8.3.3") : m_lage.neutralFundstelle)));
    }

    const Wertungsgerichtslage &m_lage;
    const int m_n;
    const bool m_tso;
    const bool m_ohneGenehmigung;
    std::vector<Pruefhinweis> m_h;
};

} // namespace

std::vector<Pruefhinweis> pruefeWertungsgericht(const Wertungsgerichtslage &lage)
{
    return Gerichtspruefung(lage).pruefe();
}

std::vector<Pruefhinweis> pruefeWertungsrichterAusfall(int vorher, int ausgefallen, int soll,
                                                       const Regelwerk &fassung, const std::vector<int> &zulaessig, bool genehmigung, bool breitensport)
{
    std::vector<Pruefhinweis> h;
    const int rest = vorher - ausgefallen;
    if (fassung.verband != "DTV" || breitensport) { // keine TSO-Fundstellen
        if (rest < kMindestWertungsrichter)
            h.push_back(fehler(satz("Mit nur noch %1 Wertungsrichtern ist keine gültige Wertung möglich (mindestens %2): "
                                    "Weiterwerten mit den übrigen ist gesperrt", zahl(rest), zahl(kMindestWertungsrichter))));
        else
            h.push_back(warnung(satz("Weiterwerten mit den übrigen ist möglich; der Ausfall steht im Turnierbericht")));
        if (rest >= kMindestWertungsrichter && rest % 2 == 0)
            h.push_back(warnung(satz("Nur noch %1 Wertungsrichter (gerade Zahl): Mehrheiten können unentschieden bleiben", zahl(rest))));
        return h;
    }
    const std::string kein = tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter);
    const std::string bericht = fundstelle(fassung, Fundstelle::Turnierbericht);
    h.push_back(warnung(
        rest < kMindestWertungsrichter
            ? satz("Austausch von Wertungsrichtern während des Turniers ist nicht zulässig (%1); Vermerk im Turnierbericht (%2)", kein,
                   bericht)
            : satz("Austausch von Wertungsrichtern während des Turniers ist nicht zulässig (%1); Weiterwerten mit den "
                   "übrigen ist möglich, Vermerk im Turnierbericht (%2)",
                   kein, bericht)));
    if (rest < kMindestWertungsrichter)
        h.push_back(fehler(satz("Mit nur noch %1 Wertungsrichtern ist keine gültige Wertung möglich (mindestens drei, D 8.1.5): "
                                "Weiterwerten mit den übrigen ist gesperrt",
                                zahl(rest))));
    else if (const WrZahlPruefung z = pruefeWertungsrichterzahl(rest, zulaessig, genehmigung, {}, fassung); z.status != WrZahl::InOrdnung)
        h.push_back(warnung(z.text));
    else if (std::find(zulaessig.begin(), zulaessig.end(), rest) != zulaessig.end())
        return h;
    else if (rest % 2 == 0)
        h.push_back(fehler(satz("Nur noch %1 Wertungsrichter (gerade Zahl): Mehrheiten können unentschieden bleiben; die TSO "
                                "sieht hier nur ungerade Zahlen vor (%2, %3)",
                                zahl(rest), fundstelle(fassung, Fundstelle::WertungsrichterZahl),
                                fundstelle(fassung, Fundstelle::GenehmigungWrZahl))));
    else if (soll > 0 && rest < soll)
        h.push_back(warnung(satz("Nur noch %1 statt %2 Wertungsrichter: weniger als die Sollzahl nur mit Genehmigung (%3)",
                                 zahl(rest), zahl(soll), fundstelle(fassung, Fundstelle::GenehmigungWrZahl))));
    return h;
}

Ersatzpruefung pruefeWertungsrichterErsatz(bool begonnen, bool chairperson, const Regelwerk &fassung)
{
    Ersatzpruefung e;
    // Zuständigkeit aus dem Regelwerk (zustaendig.ersatzVorBeginn/-NachBeginn).
    const std::string &wer = begonnen ? fassung.regeln.zustaendig.ersatzNachBeginn : fassung.regeln.zustaendig.ersatzVorBeginn;
    if (wer == "turnierleiter" && begonnen) {
        e.regel = Ersatzregel::TurnierleiterDarf;
        e.text
            = satz("Nach diesem Regelwerk setzt der Turnierleiter auch nach Turnierbeginn einen Ersatzwertungsrichter ein (%1).",
                   tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn));
        return e;
    }
    if (wer == "turnierleiter") {
        e.regel = Ersatzregel::TurnierleiterDarf;
        e.text = satz("Vor Turnierbeginn setzt der Turnierleiter einen Ersatzwertungsrichter ein (%1).",
                      tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn));
        return e;
    }
    if (fassung.verband == "WDSF") { // keine TSO-Fundstellen
        e.regel = chairperson ? Ersatzregel::NurDurchChairperson : Ersatzregel::OhneChairperson;
        e.text = chairperson ? satz("Einen Ersatzwertungsrichter setzt die Chairperson ein; ihre Entscheidung steht mit Begründung im Turnierbericht.")
                             : satz("Einen Ersatzwertungsrichter setzt bei WDSF-Turnieren die Chairperson ein. In diesem Turnier ist keine "
                                    "benannt. Bitte klären und angeben, wer entschieden hat; das steht mit Begründung im Turnierbericht.");
        return e;
    }
    if (fassung.verband == "TAF") { // H.11: Über eine andere Zahl entscheidet TAF, zum Tausch steht dort nichts
        e.regel = Ersatzregel::TurnierleiterDarf;
        e.text = satz("Wer einen Ersatzwertungsrichter einsetzt, regelt das TAF-Reglement nicht. Bitte mit dem Supervisor klären; die "
                      "Entscheidung steht mit Begründung im Turnierbericht.");
        return e;
    }
    const std::string kein = begonnen ? satz("Nach Turnierbeginn dürfen Wertungsrichter nicht ausgetauscht werden (%1).",
                                             tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter))
                                      : std::string();
    if (chairperson) {
        e.regel = Ersatzregel::NurDurchChairperson;
        e.text = (kein.empty() ? "" : kein + " ")
                 + satz("Einen Ersatzwertungsrichter kann nur die Chairperson einsetzen (%1); ihre Entscheidung wird mit "
                        "Begründung im Turnierbericht vermerkt (%2, %3).",
                        fundstelle(fassung, Fundstelle::ErsatzDurchChairperson),
                        fundstelle(fassung, Fundstelle::ChairpersonVermerk), fundstelle(fassung, Fundstelle::Turnierbericht));
    } else {
        // D 6.2 nennt den Ersatz als Kompetenz der Chairperson; wer ohne sie entscheidet, steht im Teil D nicht.
        // Deshalb keine Sperre, aber auch keine Aussage, dass der Ersatz erlaubt sei.
        e.regel = Ersatzregel::OhneChairperson;
        e.text = (kein.empty() ? "" : kein + " ")
                 + satz("Der Einsatz von Ersatzwertungsrichtern gehört zu den Kompetenzen der Chairperson (%1). In diesem Turnier ist "
                        "keine benannt; wer dann entscheidet, steht im Abschnitt D der TSO nicht. Bitte vorher klären, zum Beispiel "
                        "telefonisch mit dem LTV-Sportwart, und angeben, wer entschieden hat; das steht mit Begründung im "
                        "Turnierbericht (%2).",
                        fundstelle(fassung, Fundstelle::ErsatzDurchChairperson), fundstelle(fassung, Fundstelle::Turnierbericht));
    }
    return e;
}

std::string genehmigungsFundstelle(const Regelwerk &fassung, bool geradeGeregelt)
{
    return geradeGeregelt ? fassung.regeln.fundstellenPraefix + " D 8.1.9" : tsoFundstelle(fassung, Fundstelle::GenehmigungWrZahl);
}

WrZahlPruefung pruefeWertungsrichterzahl(int n, const std::vector<int> &zulaessig, bool genehmigung,
                                         const std::string &formName, const Regelwerk &fassung)
{
    WrZahlPruefung p;
    if (fassung.verband != "DTV" || zulaessig.empty() || n < kMindestWertungsrichter)
        return p; // nicht nach der TSO, nicht hinterlegt oder ungültig (eigener Fehler)
    if (std::find(zulaessig.begin(), zulaessig.end(), n) != zulaessig.end())
        return p;
    const bool gerade = std::all_of(zulaessig.begin(), zulaessig.end(), [](int z) { return z % 2 == 0; });
    const int groesste = *std::max_element(zulaessig.begin(), zulaessig.end());
    if (!gerade && (n > groesste || (genehmigung && n % 2 == 0)))
        return p; // mehr als vorgesehen oder gerade: Hinweis aus pruefeWertungsgericht (D 8.1.7, 8.1.8)
    std::string zahlen;
    for (std::size_t i = 0; i < zulaessig.size(); ++i)
        zahlen = i == 0                       ? zahl(zulaessig[i])
                 : i + 1 == zulaessig.size() ? satz("%1 oder %2", zahlen, zulaessig[i])
                                             : zahlen + ", " + zahl(zulaessig[i]);
    const std::string wieviele = formName.empty() ? satz("%1 Wertungsrichter", n) : satz("%1 Wertungsrichter (%2)", n, formName);
    const std::string stelle = genehmigungsFundstelle(fassung, gerade);
    if (gerade && n % 2 != 0) {
        p.status = WrZahl::Unzulaessig;
        p.text = satz("%1: vorgesehen sind %2, eine ungerade Zahl ist nicht zulässig (%3).", wieviele, zahlen, stelle);
    } else if (!genehmigung) {
        p.status = WrZahl::Unzulaessig;
        p.text = satz("%1: vorgesehen sind %2 (%3). Eine Genehmigung für weniger gibt es bei dieser Turnierform nicht.", wieviele, zahlen,
                      tsoFundstelle(fassung, Fundstelle::WertungsrichterZahl));
    } else if (gerade) {
        p.status = WrZahl::GenehmigungNoetig;
        p.text = satz("%1: vorgesehen sind %2. Eine andere gerade Zahl ist nur mit Genehmigung des LTV-Sportwarts oder der Chairperson "
                      "zulässig (%3).", wieviele, zahlen, stelle);
    } else {
        p.status = WrZahl::GenehmigungNoetig;
        p.text = satz("%1: vorgesehen sind %2 (%3). Eine andere ungerade Zahl ist nur in Ausnahmefällen mit Genehmigung des "
                      "LTV-Sportwarts oder der Chairperson zulässig (%4).",
                      wieviele, zahlen, fundstelle(fassung, Fundstelle::WertungsrichterZahl), stelle);
    }
    return p;
}

std::vector<std::string> pruefeWertungsrichterSpalten(const Kreuzwertungen &w, int wr)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t)
        for (std::size_t s = 0; s < w[t].size(); ++s)
            if (static_cast<int>(w[t][s].size()) != wr)
                h.push_back(satz("Tanz %1, Starter %2: %3 statt %4 Wertungen", zahl(static_cast<int>(t) + 1),
                                 zahl(static_cast<int>(s) + 1), zahl(static_cast<int>(w[t][s].size())), zahl(wr)));
    return h;
}

std::vector<std::string> pruefeKreuzzahl(const Kreuzwertungen &w, int soll)
{
    std::vector<std::string> h;
    for (std::size_t t = 0; t < w.size(); ++t) {
        std::size_t wr = 0;
        for (const auto &zeile : w[t])
            wr = std::max(wr, zeile.size());
        for (std::size_t j = 0; j < wr; ++j) {
            int kreuze = 0;
            for (const auto &zeile : w[t])
                kreuze += j < zeile.size() && zeile[j] ? 1 : 0;
            if (kreuze != soll)
                h.push_back(satz("Tanz %1, WR %2: %3 statt %4 Kreuze (TSO F I 6.7.3)", zahl(static_cast<int>(t) + 1),
                                 zahl(static_cast<int>(j) + 1), zahl(kreuze), zahl(soll)));
        }
    }
    return h;
}

} // namespace tz

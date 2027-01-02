#include "kern/personalplan.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>

namespace tz {

namespace {

using Art = Eignungsbefund::Art;
using Grund = Eignungsbefund::Grund;
using Stufe = Eignungsstufe;
using Bereich = Lizenzbedarf::Bereich;

bool enthaelt(const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); }

// Rang der höchsten Klasse in „C“, „A/S“ …; 0 = keine der TSO-Klassen.
int klassenrang(const std::string &klasse)
{
    int rang = 0;
    std::string wort;
    const auto fertig = [&] {
        if (wort == "E" || wort == "D" || wort == "C" || wort == "BSW")
            rang = std::max(rang, 1);
        else if (wort == "B" || wort == "A")
            rang = std::max(rang, 2);
        else if (wort == "S")
            rang = std::max(rang, 3);
        wort.clear();
    };
    for (const char c : klasse)
        if (std::isalnum(static_cast<unsigned char>(c)))
            wort += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        else
            fertig();
    fertig();
    return rang;
}

bool beginnt(const std::string &s, const char *mit) { return s.rfind(mit, 0) == 0; }
bool hat(const std::string &s, const char *teil) { return s.find(teil) != std::string::npos; }

bool istGruppe(const Turnier &t) { return hat(t.wettbewerbsart, "Formation") || t.wettbewerbsart == "SmallGroup" || hat(t.wettbewerbsart, "Small Group"); }
bool istEinzelperson(const Turnier &t) { return beginnt(t.wettbewerbsart, "Solo") || hat(t.wettbewerbsart, "Duo"); }
bool istJmc(const Turnier &t)
{
    // Solo, Duo und Small Group gibt es beim DTV auch in Standard/Latein; ohne Turnierart gilt JMC (esvIstJmc).
    if (t.turnierart.empty() && (istEinzelperson(t) || istGruppe(t)) && t.wettbewerbsart != "Formation" && t.wettbewerbsart != "Solo-Formation"
        && !hat(t.wettbewerbsart, "Synchro"))
        return true;
    return t.wettbewerbsart == "FormationJMC" || t.turnierart == "JMC" || hat(t.turnierart, "Jazz") || hat(t.turnierart, "Modern");
}

std::string sektionen(const Lizenzbedarf &b)
{
    return b.standard && b.latein ? satz("Standard und Latein") : b.latein ? satz("Latein") : b.standard ? satz("Standard") : std::string();
}

std::string folgetag(const std::string &tag)
{
    int j = 0;
    unsigned m = 0, d = 0;
    if (std::sscanf(tag.c_str(), "%d-%u-%u", &j, &m, &d) != 3)
        return tag;
    const std::chrono::year_month_day n{std::chrono::sys_days{std::chrono::year{j} / std::chrono::month{m} / std::chrono::day{d}} + std::chrono::days{1}};
    char text[16];
    std::snprintf(text, sizeof text, "%04d-%02u-%02u", static_cast<int>(n.year()), static_cast<unsigned>(n.month()), static_cast<unsigned>(n.day()));
    return text;
}

int jahr(const std::string &datum) { return datum.size() >= 4 ? std::atoi(datum.substr(0, 4).c_str()) : 0; }
std::string uhr(const std::string &iso) { return iso.size() >= 16 ? iso.substr(11, 5) : iso; }

// Dieselbe Person kann als Wertungsrichter und als Funktionär geführt sein.
std::vector<std::string> schluessel(const std::string &name, const std::string &dtvId)
{
    std::vector<std::string> l;
    if (!dtvId.empty())
        l.push_back("d:" + dtvId);
    if (const std::string n = namensschluessel(name); !n.empty())
        l.push_back(n);
    return l;
}

const std::vector<Planrolle> kRollen{Planrolle::Wertungsrichter, Planrolle::Turnierleiter, Planrolle::Beisitzer,
                                     Planrolle::Chairperson, Planrolle::Protokoll, Planrolle::Musik};

bool ueberlappt(const Einsatzzeit::Block &a, const Einsatzzeit::Block &b) { return a.von < b.bis && b.von < a.bis; }

} // namespace

std::string namensschluessel(const std::string &name)
{
    std::string s;
    for (const char c : name)
        if (c != ' ' || (!s.empty() && s.back() != ' '))
            s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    while (!s.empty() && s.back() == ' ')
        s.pop_back();
    return s.empty() ? s : "n:" + s;
}

// --- Lizenzen ----------------------------------------------------------------------

namespace {

// K 1.4.2: F/II für Landes-, Ober- und Regionalliga; Solo-Formation immer F/I.
bool untereFormationsliga(const Turnier &t)
{
    return hat(t.startklasse, "Regionalliga") || hat(t.startklasse, "Oberliga") || hat(t.startklasse, "Landesliga") || hat(t.startklasse, "Verbandsliga");
}

int verlangterRang(const Veranstaltung &v, const Turnier &t)
{
    int rang = klassenrang(t.startklasse);
    if (rang == 0 && t.startklasse.empty())
        // Ohne Klasse ausgeschrieben: die höchste, die in der Gruppe tanzen kann.
        if (const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart))
            for (const Gruppenklassen &g : w->startklassenJeGruppe)
                if (g.startgruppe == t.startgruppe)
                    for (const std::string &k : g.klassen)
                        rang = std::max(rang, klassenrang(k));
    return istEinzelperson(t) ? std::min(rang, 2) : rang; // K 1: Solo und Synchro Duo bis S-Klasse mit der A-Lizenz
}

void ergaenzeSektionen(Lizenzbedarf &b, const Turnier &t)
{
    if (t.turnierart == "Kombination")
        b.standard = b.latein = true;
    else if (hat(t.turnierart, "Latein"))
        b.latein = true;
    else if (hat(t.turnierart, "Standard"))
        b.standard = true;
    else
        for (const std::string &tanz : t.taenze)
            (istLateintanz(tanz) ? b.latein : b.standard) = true;
}

void verlangePaartanz(Lizenzbedarf &b, const Veranstaltung &v, const Turnier &t)
{
    // Ein kombiniertes Turnier verlangt die Lizenz für alle seine Klassen.
    std::vector<const Turnier *> alle{&t};
    if (const Turnier *f = fuehrendesTurnier(v, t); f && f != &t)
        alle.push_back(f);
    const auto partner = partnerturniere(v, *alle.back());
    alle.insert(alle.end(), partner.begin(), partner.end());
    bool unbekannt = false;
    for (const Turnier *x : alle) {
        const int rang = verlangterRang(v, *x);
        unbekannt = unbekannt || rang == 0;
        b.stufe = std::max(b.stufe, rang);
        ergaenzeSektionen(b, *x);
    }
    if (unbekannt && b.stufe < 3)
        b.stufe = 0;
    const std::string s = sektionen(b);
    b.text = b.nominierung    ? satz("WR-S %1 mit Nominierung (%2)", s, b.meisterschaft ? "DM" : "RL")
             : b.stufe == 1 ? satz("WR-C oder höher")
             : b.stufe == 2 ? satz("WR-A %1 oder höher", s)
             : b.stufe == 3 ? satz("WR-S %1", s)
                            : satz("je nach Startklasse (keine bekannte Klasse eingetragen)");
}

} // namespace

Lizenzbedarf lizenzbedarf(const Veranstaltung &v, const Turnier &t)
{
    Lizenzbedarf b;
    if (verbandDesTurniers(t) == Verband::WDSF) {
        b.bereich = Bereich::Wdsf;
        b.text = satz("WDSF-Lizenz als Wertungsrichter");
        return b;
    }
    if (verbandDesTurniers(t) == Verband::TAF) { // Lizenzbuch des TAF (F.2.8.16); das Programm kennt es nicht
        b.bereich = Bereich::Taf;
        b.text = satz("TAF-Lizenz als Wertungsrichter");
        return b;
    }
    b.nominierung = vomDtvVergeben(t.turnierform);
    b.meisterschaft = b.nominierung && t.turnierform != "RLT";
    if (istJmc(t)) {
        b.bereich = Bereich::Jmc;
        b.stufe = istGruppe(t) ? 1 : 2;
        b.text = b.stufe == 1 ? satz("WR-J1 (JMC I)") : satz("WR-J2 oder WR-J1 (JMC)");
        return b;
    }
    if (istGruppe(t)) {
        b.bereich = Bereich::Formation;
        b.stufe = untereFormationsliga(t) && t.wettbewerbsart != "Solo-Formation" && !b.nominierung ? 2 : 1;
        b.text = b.stufe == 1 ? satz("WR-F1 (Formation I)") : satz("WR-F2 oder WR-F1 (Formation)");
        return b;
    }
    verlangePaartanz(b, v, t);
    return b;
}

std::string titelOderArt(const Turnier &t)
{
    if (!t.titel.empty())
        return t.titel;
    std::string s;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *x : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!x->empty())
            s += (s.empty() ? "" : " ") + *x;
    return s;
}

int besetzungssoll(const Veranstaltung &v, const Turnier &t)
{
    const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart);
    return w ? w->sollWertungsrichter(t.turnierform) : 0;
}

std::string leitungslizenz(const Turnier &t) { return istJmc(t) ? "TL-JMC" : "TL"; }

namespace {

class WrLizenzurteil
{
public:
    WrLizenzurteil(const Lizenzbedarf &b, const std::vector<std::string> &lizenzen) : m_b(b), m_lizenzen(lizenzen) {}

    Eignungsbefund urteil() const { return m_b.bereich == Bereich::Formation || m_b.bereich == Bereich::Jmc ? gruppe() : paartanz(); }

private:
    // Paartanz: je Turnierart die beste Lizenz; bei einer Kombination zählt die schwächere Seite.
    struct Beste {
        int rang = -1; // 0 = D, 1 = C, 2 = B, 3 = A, 4 = S, 5 = S-RL, 6 = S-DM
        std::string name;
    };

    static Eignungsbefund ergebnis(Stufe s, std::string text)
    {
        Eignungsbefund e;
        e.stufe = s;
        e.text = std::move(text);
        return e;
    }
    static Eignungsbefund passt(const std::string &womit) { return ergebnis(Stufe::Passt, satz("Lizenz passt: %1", womit)); }
    Eignungsbefund nein() const
    {
        std::string gefuehrt;
        for (const std::string &l : m_lizenzen)
            gefuehrt += (gefuehrt.empty() ? "" : ", ") + l;
        return ergebnis(Stufe::Nein, gefuehrt.empty() ? satz("Keine Lizenz. Nötig: %1 (TSO K 1)", m_b.text)
                                                      : satz("Lizenz reicht nicht: %1. Nötig: %2 (TSO K 1)", gefuehrt, m_b.text));
    }
    static Eignungsbefund veraltet(const Beste &x)
    {
        return ergebnis(Stufe::Klaeren, satz("%1 steht nicht mehr in der Tabelle TSO K 1: Gültigkeit klären", x.name));
    }
    static Eignungsbefund angabeFehlt(const Beste &x)
    {
        return ergebnis(Stufe::Klaeren, satz("Startklasse oder Turnierart fehlt: Ob %1 reicht, bitte selbst prüfen", x.name));
    }

    Eignungsbefund gruppe() const
    {
        const char *eins = m_b.bereich == Bereich::Jmc ? "WR-J1" : "WR-F1";
        const char *zwei = m_b.bereich == Bereich::Jmc ? "WR-J2" : "WR-F2";
        const std::string *zweite = nullptr;
        for (const std::string &l : m_lizenzen) {
            // „WR-F-BL“ und „WR-F-DM“ führt die ESV für Bundesliga und DM: Formation I.
            if (beginnt(l, eins) || (m_b.bereich == Bereich::Formation && (l == "WR-F-BL" || l == "WR-F-DM")))
                return passt(l);
            if (beginnt(l, zwei))
                zweite = &l;
        }
        return zweite && m_b.stufe == 2 ? passt(*zweite) : nein();
    }

    static int rangDer(const std::string &l)
    {
        static constexpr std::pair<const char *, int> kRaenge[] = {{"WR-S-DM", 6}, {"WR-S-RL", 5}, {"WR-S", 4}, {"WR-A", 3},
                                                                   {"WR-B", 2},    {"WR-C", 1},    {"WR-D", 0}};
        for (const auto &[anfang, rang] : kRaenge)
            if (beginnt(l, anfang))
                return rang;
        return -1;
    }

    // Ohne Angabe zur Turnierart gilt die bessere Seite, dann aber nur zum Klären.
    bool artUnbekannt() const { return !m_b.standard && !m_b.latein; }

    Beste beste() const
    {
        Beste standard, latein;
        for (const std::string &l : m_lizenzen) {
            const int rang = rangDer(l);
            const bool nurStd = hat(l, "-Std"), nurLat = hat(l, "-Lat");
            if (!nurLat && rang > standard.rang)
                standard = {rang, l};
            if (!nurStd && rang > latein.rang)
                latein = {rang, l};
        }
        if (m_b.standard && m_b.latein) // C, D sind nicht nach Turnierart geteilt und gelten für beide.
            return {std::min(standard.rang, latein.rang), standard.name == latein.name ? standard.name : standard.name + ", " + latein.name};
        if (artUnbekannt())
            return standard.rang >= latein.rang ? standard : latein;
        return m_b.standard ? standard : latein;
    }

    Eignungsbefund paartanz() const
    {
        const Beste x = beste();
        if (x.rang < 0)
            return nein();
        if (m_b.nominierung) {
            if (x.rang < 5)
                return nein();
            if (x.rang == 5 && m_b.meisterschaft)
                return ergebnis(Stufe::Klaeren, satz("%1 gilt für Ranglistenturniere; für dieses Turnier Nominierung klären (TSO K 1)", x.name));
            return passt(x.name);
        }
        if (x.rang == 0) // D und B kennt die Tabelle K 1 nicht mehr, die ESV führt sie noch
            return m_b.stufe == 1 ? veraltet(x) : nein();
        const int erreicht = x.rang >= 4 ? 3 : x.rang == 3 ? 2 : 1;
        if (m_b.stufe == 0)
            return erreicht == 3 && !artUnbekannt() ? passt(x.name) : angabeFehlt(x);
        if (erreicht < m_b.stufe)
            return x.rang == 2 && m_b.stufe == 2 ? veraltet(x) : nein();
        return artUnbekannt() && m_b.stufe > 1 ? angabeFehlt(x) : passt(x.name);
    }

    const Lizenzbedarf &m_b;
    const std::vector<std::string> &m_lizenzen;
};

} // namespace

Eignungsbefund beurteileWrLizenz(const Lizenzbedarf &b, const std::vector<std::string> &lizenzen) { return WrLizenzurteil(b, lizenzen).urteil(); }

// --- Einsatzzeiten -------------------------------------------------------------------

namespace {

// false: schon vorbei
bool uebernimmPrognose(Einsatzzeit::Block &b, const Prognosezeit &x)
{
    if (x.stand == Prognosezeit::Stand::Beendet)
        return false;
    if (!x.start.empty())
        b.von = x.start;
    if (!x.ende.empty())
        b.bis = x.ende;
    return true;
}

std::set<int> eingeplanteTurniere(const Veranstaltung &v)
{
    std::set<int> geplant;
    for (const Zeitplantag &z : v.zeitplan.tage)
        for (const Zeitplanposition &p : z.positionen)
            if (p.turnierId)
                geplant.insert(p.turnierId);
    return geplant;
}

// Nicht eingeplante Turniere bekommen auf einer Kopie einen eigenen, gedachten Tag.
Veranstaltung mitGedachtenTagen(const Veranstaltung &v, const std::set<int> &geplant)
{
    Veranstaltung kopie = v;
    for (const Turnier &t : v.turniere)
        if (!geplant.count(t.id) && !t.datum.empty() && !t.uhrzeit.empty())
            planeTurnierEin(kopie, t.id, t.datum.substr(0, 10), -t.id);
    return kopie;
}

} // namespace

std::vector<Einsatzzeit> einsatzzeiten(const Veranstaltung &v, const std::string &jetzt)
{
    const std::set<int> geplant = eingeplanteTurniere(v);
    const Veranstaltung kopie = mitGedachtenTagen(v, geplant);
    const Zeitplanrechnung rechnung = berechneZeitplan(kopie);
    Zeitplanprognose prognose;
    std::string heute;
    if (jetzt.size() >= 10) {
        heute = jetzt.substr(0, 10);
        prognose = berechnePrognose(v, heute, jetzt);
    }

    std::map<int, Einsatzzeit> nach;
    for (const Turnier &t : v.turniere) {
        nach[t.id].turnierId = t.id;
        nach[t.id].geschaetzt = !geplant.count(t.id);
    }
    for (const Zeitplantag &tag : kopie.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            const auto it = nach.find(p.turnierId);
            const Planzeit *z = rechnung.zeit(p.id);
            if (it == nach.end() || !z || z->ohneRunde || z->start.empty())
                continue;
            it->second.ohneZeit = false;
            Einsatzzeit::Block b{tag.tag, z->start, z->ende, tag.flaecheId};
            if (tag.flaecheId < 0)
                b.flaecheId = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return t.id == p.turnierId; })->flaecheId;
            else if (const Prognosezeit *x = tag.tag == heute ? prognose.zeit(p.id) : nullptr; x && !uebernimmPrognose(b, *x))
                continue;
            if (p.art == Positionsart::Runde || p.art == Positionsart::Tanz)
                it->second.runden.push_back(b);
            it->second.mitEhrung.push_back(b);
        }
    std::vector<Einsatzzeit> l;
    for (const Turnier &t : v.turniere) {
        Einsatzzeit &e = nach[t.id];
        for (auto *b : {&e.runden, &e.mitEhrung})
            std::sort(b->begin(), b->end(), [](const auto &x, const auto &y) { return x.von < y.von; });
        l.push_back(std::move(e));
    }
    return l;
}

// --- Verfügbarkeit ----------------------------------------------------------------------

const Verfuegbarkeit *verfuegbarkeitAm(const std::vector<Verfuegbarkeit> &l, const std::string &tag)
{
    const auto it = std::find_if(l.begin(), l.end(), [&](const Verfuegbarkeit &x) { return x.tag == tag; });
    return it == l.end() ? nullptr : &*it;
}

void entferneVerfuegbarkeit(std::vector<Verfuegbarkeit> &l, const std::string &tag)
{
    std::erase_if(l, [&](const Verfuegbarkeit &x) { return x.tag == tag; });
}

void setzeVerfuegbarkeit(std::vector<Verfuegbarkeit> &l, const Verfuegbarkeit &x)
{
    entferneVerfuegbarkeit(l, x.tag);
    l.push_back(x);
    std::sort(l.begin(), l.end(), [](const auto &a, const auto &b) { return a.tag < b.tag; });
}

// --- Eignung ------------------------------------------------------------------------------

Eignungsstufe Eignung::stufe() const
{
    Stufe s = Stufe::Passt;
    for (const Eignungsbefund &b : befunde)
        s = std::max(s, b.stufe);
    return s;
}
Eignungsstufe Eignung::stufe(Eignungsbefund::Art art) const
{
    Stufe s = Stufe::Passt;
    for (const Eignungsbefund &b : befunde)
        if (b.art == art)
            s = std::max(s, b.stufe);
    return s;
}

struct Personalplan::Eintrag {
    int id = 0;
    bool richter = false;
    std::string name, dtvId;
    Verein verein;
    EsvLizenzstand lizenzen;
    std::vector<Verfuegbarkeit> verfuegbar;
    std::vector<std::string> schluessel;
};

// Angaben zur Verfügbarkeit gelten auch, wenn sie am anderen Eintrag derselben Person stehen.
template <typename T> static void ergaenzeVerfuegbarkeit(std::vector<Verfuegbarkeit> &verfuegbar, const std::vector<std::string> &eigene, const std::vector<T> &liste)
{
    for (const T &x : liste) {
        const std::vector<std::string> l = schluessel(x.name, x.verbandsId);
        if (std::find_first_of(l.begin(), l.end(), eigene.begin(), eigene.end()) == l.end())
            continue;
        for (const Verfuegbarkeit &a : x.verfuegbar)
            if (!verfuegbarkeitAm(verfuegbar, a.tag))
                verfuegbar.push_back(a);
    }
}

// Schlüssel aller, die in diesem Turnier tanzen.
static std::set<std::string> tanzende(const Veranstaltung &v, const Turnier &t)
{
    std::set<std::string> l;
    const auto aktiv = [&](const Person &p) {
        const std::vector<std::string> x = schluessel(p.vorname + " " + p.nachname, p.dtvId);
        l.insert(x.begin(), x.end());
    };
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = startet(m) ? findeStarter(v, m.starterId) : nullptr) {
            aktiv(s->partner);
            aktiv(s->partnerin);
            for (const Aktiver &a : s->aufstellung) // Team: wer zur Startaufstellung gehört
                if (a.startet)
                    aktiv(a.person);
        }
    return l;
}

Personalplan::Eintrag Personalplan::eintrag(Planrolle r, int id) const
{
    Eintrag p;
    const auto fuelle = [&](const auto *x) {
        if (x)
            p = {id, r == Planrolle::Wertungsrichter, x->name, x->verbandsId, x->verein, x->esvLizenzen, x->verfuegbar, schluessel(x->name, x->verbandsId)};
    };
    if (r == Planrolle::Wertungsrichter)
        fuelle(findeWertungsrichter(m_v, id));
    else
        fuelle(findeFunktionaer(m_v, id));
    if (p.richter)
        ergaenzeVerfuegbarkeit(p.verfuegbar, p.schluessel, m_v.funktionaere);
    else
        ergaenzeVerfuegbarkeit(p.verfuegbar, p.schluessel, m_v.wertungsrichter);
    return p;
}

Personalplan::Personalplan(const Veranstaltung &v, Lizenzquellen quellen, const std::string &jetzt) : m_v(v), m_quellen(std::move(quellen))
{
    for (Einsatzzeit &e : einsatzzeiten(v, jetzt))
        m_zeiten.emplace(e.turnierId, std::move(e));
    // Einmal vorab: je Person und Einsatz alle Turniere abzusuchen hält große Veranstaltungen auf.
    for (const Turnier &f : v.turniere)
        for (int id : f.kombination.mitTurnierIds)
            if (id != f.id)
                m_fuehrend.emplace(id, f.id); // wie fuehrendesTurnier: das erste gilt
    for (const Turnier &t : v.turniere) {
        if (t.ablauf.zustand == Ablaufzustand::Ausgefallen)
            continue;
        for (const Planrolle r : kRollen)
            for (int id : eingeteilte(t, r))
                for (const std::string &s : eintrag(r, id).schluessel)
                    m_belegungen[s].push_back({t.id, r});
        m_aktive[t.datum.substr(0, 10)].merge(tanzende(v, t));
    }
}

const Einsatzzeit *Personalplan::zeit(int turnierId) const
{
    const auto it = m_zeiten.find(turnierId);
    return it == m_zeiten.end() ? nullptr : &it->second;
}

void Personalplan::pruefeLizenz(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const
{
    const auto dazu = [&](Stufe s, std::string text) { e.befunde.push_back({Art::Lizenz, s, std::move(text), Grund::Keiner, 0}); };
    const bool wdsf = verbandDesTurniers(t) == Verband::WDSF;
    if (r == Planrolle::Protokoll || (r == Planrolle::Musik && !wdsf))
        return; // keine Lizenz vorgeschrieben
    if (wdsf) {
        if (r == Planrolle::Turnierleiter || r == Planrolle::Beisitzer)
            return;
        if (m_quellen.wdsf)
            e.befunde.push_back(m_quellen.wdsf(t, r, p.id));
        else
            dazu(Stufe::Klaeren, satz("WDSF-Lizenz nicht geprüft: kein gültiger Bestand der WDSF auf diesem Rechner"));
        return;
    }
    if (verbandDesTurniers(t) == Verband::TAF) { // Lizenzen des DTV sagen nichts, die des TAF kennt das Programm nicht
        if (r == Planrolle::Wertungsrichter)
            dazu(Stufe::Klaeren, satz("TAF-Lizenz nicht geprüft: Das Programm kennt sie nicht"));
        return;
    }
    pruefeDtvLizenz(e, t, p);
}

void Personalplan::pruefeDtvLizenz(Eignung &e, const Turnier &t, const Eintrag &p) const
{
    const auto dazu = [&](Stufe s, std::string text) { e.befunde.push_back({Art::Lizenz, s, std::move(text), Grund::Keiner, 0}); };
    const int soll = jahr(t.datum);
    const bool auslaender = !p.verein.nation.empty() && p.verein.nation != "GER" && p.verein.nation != "DEU" && p.verein.nation != "Deutschland";
    if (p.dtvId.empty()) {
        dazu(Stufe::Klaeren, auslaender && p.richter ? satz("Ohne DTV-Lizenz: Einsatz muss der DTV-Sportwart genehmigen (TSO D 9.6)")
                                                     : satz("Lizenz nicht prüfbar: keine DTV-ID eingetragen"));
        return;
    }
    EsvLizenzstand s = p.lizenzen;
    if ((s.abgerufen.empty() || (soll > 0 && s.jahr != soll)) && m_quellen.esv)
        if (EsvLizenzstand x = m_quellen.esv(p.dtvId, soll); !x.abgerufen.empty())
            s = std::move(x);
    if (s.abgerufen.empty()) {
        dazu(Stufe::Klaeren, satz("Lizenz nicht prüfbar: noch nicht bei der ESV abgefragt"));
        return;
    }
    if (s.unbekannt) {
        dazu(Stufe::Nein, satz("Die ESV kennt die DTV-ID %1 nicht", p.dtvId));
        return;
    }
    Eignungsbefund b;
    if (p.richter) {
        b = beurteileWrLizenz(lizenzbedarf(m_v, t), s.lizenzen);
    } else {
        const std::string noetig = leitungslizenz(t);
        const bool da = std::find(s.lizenzen.begin(), s.lizenzen.end(), noetig) != s.lizenzen.end();
        b.stufe = da ? Stufe::Passt : Stufe::Nein;
        b.text = da ? satz("Lizenz passt: %1", noetig) : satz("Turnierleiterlizenz „%1“ fehlt (TSO J 1)", noetig);
    }
    b.art = Art::Lizenz;
    if (b.stufe == Stufe::Passt && soll > 0 && s.jahr != soll) {
        b.stufe = Stufe::Klaeren;
        b.text = satz("%1, aber nur für das Lizenzjahr %2 abgefragt", b.text, s.jahr);
    }
    e.befunde.push_back(std::move(b));
}

void Personalplan::pruefeZeit(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const
{
    static const std::vector<Einsatzzeit::Block> keine;
    const Einsatzzeit *z = zeit(t.id);
    const auto &bloecke = z ? z->bloecke(r) : keine;

    // Je Tag von der ersten bis zur letzten Runde: Dazwischen geht niemand nach Hause.
    std::map<std::string, std::pair<std::string, std::string>> tage;
    for (const Einsatzzeit::Block &b : bloecke) {
        auto &[von, bis] = tage.try_emplace(b.tag, b.von, b.bis).first->second;
        von = std::min(von, b.von);
        bis = std::max(bis, b.bis);
    }
    if (tage.empty() && !t.datum.empty())
        tage[t.datum.substr(0, 10)]; // ohne Uhrzeit zählt nur der Tag
    for (const auto &[tag, spanne] : tage)
        pruefeVerfuegbarkeit(e, p, tag, spanne);
    pruefeAndereEinsaetze(e, t, p, z, bloecke);
}

static const Einsatzzeit::Block *ersteUeberlappung(const Einsatzzeit &anderes, const std::set<Planrolle> &rollen, const std::vector<Einsatzzeit::Block> &bloecke)
{
    for (const Planrolle rolle : rollen)
        for (const Einsatzzeit::Block &b : anderes.bloecke(rolle))
            if (std::any_of(bloecke.begin(), bloecke.end(), [&](const Einsatzzeit::Block &a) { return ueberlappt(a, b); }))
                return &b;
    return nullptr;
}

void Personalplan::pruefeVerfuegbarkeit(Eignung &e, const Eintrag &p, const std::string &tag, const std::pair<std::string, std::string> &spanne) const
{
    const auto dazu = [&](Stufe s, std::string text) { e.befunde.push_back({Art::Zeit, s, std::move(text), Grund::Keiner, 0}); };
    if (p.richter && wrAnwesenheit(m_v, p.id, tag) == WrAnwesenheit::Abgemeldet)
        dazu(Stufe::Nein, satz("Beim Check-in abgemeldet"));
    const Verfuegbarkeit *a = verfuegbarkeitAm(p.verfuegbar, tag);
    if (!a) {
        if (!p.verfuegbar.empty())
            dazu(Stufe::Klaeren, satz("Für diesen Tag keine Verfügbarkeit angegeben"));
        return;
    }
    if (a->abwesend) {
        dazu(Stufe::Nein, satz("An diesem Tag nicht verfügbar"));
        return;
    }
    if (spanne.first.empty()) {
        if (!a->von.empty() || !a->bis.empty())
            dazu(Stufe::Klaeren, satz("Nur zeitweise verfügbar, das Turnier hat aber noch keine Uhrzeit"));
        return;
    }
    const std::string ab = a->von.empty() ? std::string() : tag + "T" + a->von + ":00";
    const bool ueberNacht = !a->bis.empty() && !a->von.empty() && a->bis <= a->von;
    const std::string bis = a->bis.empty() ? std::string() : (ueberNacht ? folgetag(tag) : tag) + "T" + a->bis + ":00";
    if (!ab.empty() && spanne.first < ab)
        dazu(Stufe::Nein, satz("Erst ab %1 verfügbar, Beginn %2", a->von, uhr(spanne.first)));
    if (!bis.empty() && spanne.second > bis)
        dazu(Stufe::Nein, satz("Nur bis %1 verfügbar, Ende %2", a->bis, uhr(spanne.second)));
}

std::map<int, std::set<Planrolle>> Personalplan::andereEinsaetze(const Turnier &t, const Eintrag &p) const
{
    std::map<int, std::set<Planrolle>> einsaetze;
    for (const std::string &s : p.schluessel)
        if (const auto it = m_belegungen.find(s); it != m_belegungen.end())
            for (const Belegung &b : it->second)
                if (b.turnierId != t.id)
                    einsaetze[b.turnierId].insert(b.rolle);
    return einsaetze;
}

void Personalplan::pruefeAndereEinsaetze(Eignung &e, const Turnier &t, const Eintrag &p, const Einsatzzeit *z, const std::vector<Einsatzzeit::Block> &bloecke) const
{
    const auto dazu = [&](Stufe s, std::string text) { e.befunde.push_back({Art::Zeit, s, std::move(text), Grund::Keiner, 0}); };
    // Andere Einsätze derselben Person. Auf derselben Fläche dürfen sich Turniere
    // abwechseln; belegt ist nur, wer in einem Block gleichzeitig gebraucht wird.
    const std::map<int, std::set<Planrolle>> einsaetze = andereEinsaetze(t, p);
    const std::string tag = t.datum.substr(0, 10);
    const auto fuehrend = [this](int id) {
        const auto it = m_fuehrend.find(id);
        return it == m_fuehrend.end() ? id : it->second;
    };
    bool offen = false; // Einsatz am selben Tag, aber eine der Uhrzeiten fehlt
    for (const auto &[id, rollen] : einsaetze) {
        const auto x = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id = id](const Turnier &y) { return y.id == id; });
        if (x == m_v.turniere.end())
            continue;
        if (x->datum.substr(0, 10) == tag)
            ++e.einsaetze;
        if (fuehrend(t.id) == fuehrend(x->id))
            continue; // zusammen getanzt
        const Einsatzzeit *anderes = zeit(id);
        if (!z || !anderes)
            continue;
        offen = offen || (x->datum.substr(0, 10) == tag && (z->ohneZeit || anderes->ohneZeit));
        const Einsatzzeit::Block *treffer = ersteUeberlappung(*anderes, rollen, bloecke);
        if (!treffer)
            continue;
        const bool sicher = !z->geschaetzt && !anderes->geschaetzt;
        dazu(sicher ? Stufe::Nein : Stufe::Klaeren,
             sicher ? satz("Gleichzeitig bei „%1“ eingeteilt (%2–%3)", titelOderArt(*x), uhr(treffer->von), uhr(treffer->bis))
                    : satz("Vermutlich gleichzeitig bei „%1“ eingeteilt (%2–%3, geschätzt ohne Zeitplan)", titelOderArt(*x), uhr(treffer->von), uhr(treffer->bis)));
        e.befunde.back().grund = Grund::Gleichzeitig;
        e.befunde.back().andererTurnierId = id;
    }
    if (offen)
        dazu(Stufe::Klaeren, satz("Weitere Einsätze am selben Tag: Ohne Uhrzeiten ist nicht prüfbar, ob sie sich überschneiden"));
    e.anwesend = p.richter && !tag.empty() && wrAnwesenheit(m_v, p.id, tag) == WrAnwesenheit::Anwesend;
}

void Personalplan::pruefeRegeln(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p, int statt) const
{
    pruefeZweiteAufgabe(e, t, r, p);
    if (!p.richter || verbandDesTurniers(t) != Verband::DTV) // ab hier TSO
        return;
    pruefeTanztSelbst(e, t, p);
    pruefeHerkunft(e, t, p, statt);
}

void Personalplan::pruefeZweiteAufgabe(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const
{
    const auto dazu = [&](Stufe s, Grund grund, std::string text) { e.befunde.push_back({Art::Regel, s, std::move(text), grund, 0}); };
    // Zweite Aufgabe im selben Turnier (die eigene Rolle und die des Ersetzten zählen nicht).
    // Turnierleiter und Beisitzer in einer Person sind nach der TSO erlaubt (D 4.4).
    const auto personalunion = [&t](Planrolle a, Planrolle b) {
        return beisitzerVorgesehen(t) && ((a == Planrolle::Turnierleiter && b == Planrolle::Beisitzer) || (a == Planrolle::Beisitzer && b == Planrolle::Turnierleiter));
    };
    bool wertet = false, leitet = false;
    for (const std::string &s : p.schluessel)
        if (const auto it = m_belegungen.find(s); it != m_belegungen.end())
            for (const Belegung &b : it->second)
                if (b.turnierId == t.id && b.rolle != r && !personalunion(b.rolle, r))
                    (b.rolle == Planrolle::Wertungsrichter ? wertet : leitet) = true;
    if (wertet || (leitet && p.richter))
        dazu(Stufe::Nein, Grund::ZweiteAufgabe, satz("Hat in diesem Turnier schon eine andere Aufgabe (Wertung und Leitung zugleich geht nicht)"));
    else if (leitet)
        dazu(Stufe::Klaeren, Grund::ZweiteAufgabe, satz("Hat in diesem Turnier schon eine andere Aufgabe in der Turnierleitung"));
}

void Personalplan::pruefeTanztSelbst(Eignung &e, const Turnier &t, const Eintrag &p) const
{
    const auto dazu = [&](Stufe s, Grund grund, std::string text) { e.befunde.push_back({Art::Regel, s, std::move(text), grund, 0}); };
    const bool breitensport = istBreitensportwettbewerb(t); // die TSO gilt dort nicht (Anhang 8 I.1): nur Hinweise
    if (const auto it = m_aktive.find(t.datum.substr(0, 10)); it != m_aktive.end())
        for (const std::string &s : p.schluessel)
            if (it->second.count(s)) {
                if (breitensport)
                    dazu(Stufe::Klaeren, Grund::TanztSelbst, satz("Tanzt am selben Tag selbst"));
                else
                    dazu(Stufe::Nein, Grund::TanztSelbst, satz("Tanzt am selben Tag selbst (TSO D 11.10)"));
                break;
            }
}

// Das übrige Wertungsgericht, verglichen mit der Person.
struct Personalplan::Gerichtsherkunft {
    int gleicherVerein = 0, gleicherLtv = 0;
    std::string aehnlich;
    std::map<std::string, int> jeVerein;
};

Personalplan::Gerichtsherkunft Personalplan::gerichtsherkunft(const Turnier &t, const Eintrag &p, int statt) const
{
    Gerichtsherkunft g;
    for (int id : t.wertungsrichterIds)
        if (const Wertungsrichter *w = id == p.id || id == statt ? nullptr : findeWertungsrichter(m_v, id)) {
            if (!w->verein.name.empty())
                ++g.jeVerein[w->verein.name];
            g.gleicherVerein += !p.verein.name.empty() && w->verein.name == p.verein.name;
            g.gleicherLtv += !p.verein.ltv.empty() && w->verein.ltv == p.verein.ltv;
            if (vereinAehnlich(p.verein, w->verein))
                g.aehnlich = w->verein.name;
        }
    return g;
}

void Personalplan::pruefeHerkunft(Eignung &e, const Turnier &t, const Eintrag &p, int statt) const
{
    const auto dazu = [&](Stufe s, Grund grund, std::string text) { e.befunde.push_back({Art::Regel, s, std::move(text), grund, 0}); };
    const bool breitensport = istBreitensportwettbewerb(t);
    const Gerichtsherkunft g = gerichtsherkunft(t, p, statt);
    if (!g.aehnlich.empty() && !breitensport)
        dazu(Stufe::Klaeren, Grund::Verein, satz("Aus dem Verein %1 wertet schon jemand, vermutlich derselbe Verein in anderer Schreibweise (TSO D 8.3.3)", g.aehnlich));
    if (g.gleicherLtv > 0 && vomPraesidiumAusgeschrieben(t, regelnDesTurniers(m_v, t)))
        dazu(Stufe::Nein, Grund::Landesverband, satz("Aus dem Landesverband %1 wertet schon jemand (TSO D 8.3.1)", p.verein.ltv));
    bool startetVerein = false;
    const std::string neutral = vereinsneutral(t, regelnDesTurniers(m_v, t));
    const Wettbewerbsart *art = regelnDesTurniers(m_v, t).wettbewerbsart(t.wettbewerbsart);
    const bool trainer = art && !art->wertungsrichtereinsatz.trainerFundstelle.empty();
    if (g.gleicherVerein == 0 && neutral.empty() && !trainer)
        return; // die Meldungen durchzugehen dauert bei großen Veranstaltungen
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = startet(m) ? findeStarter(m_v, m.starterId) : nullptr) {
            startetVerein = startetVerein || (!p.verein.name.empty() && s->verein.name == p.verein.name);
            if (trainer && istTrainer(*s, p.name)) // G I 11.13.2, I 31.1
                dazu(Stufe::Klaeren, Grund::Verein, satz("Ist in den Stammdaten Trainer von %1 und darf dort nicht werten (%2)", anzeigename(*s),
                                                         regelnDesTurniers(m_v, t).regeln.fundstellenPraefix + " " + art->wertungsrichtereinsatz.trainerFundstelle));
        }
    if (!neutral.empty() && startetVerein) {
        dazu(Stufe::Nein, Grund::Verein, satz("Hat die Lizenz für den teilnehmenden Verein %1 (%2)", p.verein.name, neutral));
        return;
    }
    if (g.gleicherVerein > 0)
        pruefeGleichenVerein(e, t, p, g, startetVerein);
}

void Personalplan::pruefeGleichenVerein(Eignung &e, const Turnier &t, const Eintrag &p, const Gerichtsherkunft &g, bool startetVerein) const
{
    const auto dazu = [&](Stufe s, Grund grund, std::string text) { e.befunde.push_back({Art::Regel, s, std::move(text), grund, 0}); };
    if (istBreitensportwettbewerb(t)) {
        dazu(Stufe::Klaeren, Grund::Verein, satz("Aus dem Verein %1 wertet schon jemand", p.verein.name));
        return;
    }
    // D 8.3.3: ab fünf Wertungsrichtern genau einmal zwei eines Vereins, wenn niemand aus ihm startet.
    const bool andererDoppelt = std::any_of(g.jeVerein.begin(), g.jeVerein.end(), [&](const auto &x) { return x.first != p.verein.name && x.second > 1; });
    const int zahl = std::max(besetzungssoll(m_v, t), static_cast<int>(t.wertungsrichterIds.size()));
    if (g.gleicherVerein > 1 || startetVerein || andererDoppelt || zahl < 5)
        dazu(Stufe::Nein, Grund::Verein, satz("Aus dem Verein %1 wertet schon jemand (TSO D 8.3.3)", p.verein.name));
    else
        dazu(Stufe::Klaeren, Grund::Verein, satz("Zweiter Wertungsrichter aus %1: nur einmal erlaubt, wenn niemand aus dem Verein startet (TSO D 8.3.3)", p.verein.name));
}

Eignung Personalplan::pruefe(const Turnier &t, Planrolle r, int personId, int statt) const
{
    Eignung e;
    e.personId = personId;
    const Eintrag p = eintrag(r, personId);
    if (p.id == 0)
        return e;
    pruefeLizenz(e, t, r, p);
    if (istBreitensportwettbewerb(t)) { // Anhang 8 I.2.2: Lizenz nur empfohlen
        const bool fehlt = e.stufe() == Stufe::Nein;
        e.befunde.clear();
        if (fehlt)
            e.befunde.push_back({Art::Lizenz, Stufe::Klaeren, satz("Keine passende Lizenz; im Breitensport nur empfohlen"), Grund::Keiner, 0});
    }
    pruefeZeit(e, t, r, p);
    pruefeRegeln(e, t, r, p, statt);
    return e;
}

std::vector<Eignung> Personalplan::kandidaten(const Turnier &t, Planrolle r, int statt) const
{
    std::vector<Eignung> l;
    const std::vector<int> schon = eingeteilte(t, r);
    const auto sammle = [&](const auto &liste) {
        for (const auto &x : liste)
            if (!enthaelt(schon, x.id))
                l.push_back(pruefe(t, r, x.id, statt));
    };
    if (r == Planrolle::Wertungsrichter)
        sammle(m_v.wertungsrichter);
    else
        sammle(m_v.funktionaere);
    std::stable_sort(l.begin(), l.end(), [](const Eignung &a, const Eignung &b) {
        if (a.stufe() != b.stufe())
            return a.stufe() < b.stufe();
        if (a.anwesend != b.anwesend)
            return a.anwesend;
        return a.einsaetze < b.einsaetze;
    });
    return l;
}

Personalplan::Besetzung Personalplan::besetzung(const Turnier &t) const
{
    Besetzung b;
    b.soll = besetzungssoll(m_v, t);
    b.ist = static_cast<int>(t.wertungsrichterIds.size());
    b.ohneLeitung = verbandDesTurniers(t) == Verband::WDSF ? !t.rollen.chairmanId
                                                           : !t.rollen.turnierleiterId || (beisitzerVorgesehen(t) && t.rollen.beisitzerIds.empty());
    for (const Planrolle r : kRollen)
        for (int id : eingeteilte(t, r)) {
            const Stufe s = pruefe(t, r, id).stufe();
            b.nein += s == Stufe::Nein;
            b.klaeren += s == Stufe::Klaeren;
        }
    return b;
}

// --- Einteilen ------------------------------------------------------------------------------

std::vector<int> eingeteilte(const Turnier &t, Planrolle r)
{
    const auto einer = [](int id) { return id ? std::vector<int>{id} : std::vector<int>{}; };
    switch (r) {
    case Planrolle::Wertungsrichter: return t.wertungsrichterIds;
    case Planrolle::Turnierleiter: return einer(t.rollen.turnierleiterId);
    case Planrolle::Beisitzer: return t.rollen.beisitzerIds;
    case Planrolle::Chairperson: return einer(t.rollen.chairmanId);
    case Planrolle::Protokoll: return t.rollen.protokollIds;
    case Planrolle::Musik: return t.rollen.musikIds;
    }
    return {};
}

std::vector<int> wertungsgerichtMit(const Veranstaltung &v, const Turnier &t, int neu, int statt)
{
    std::vector<int> l;
    for (const Wertungsrichter &w : v.wertungsrichter)
        if (w.id != statt && (w.id == neu || enthaelt(t.wertungsrichterIds, w.id)))
            l.push_back(w.id);
    return l;
}

Rollen rollenMit(const Rollen &r, Planrolle rolle, int neu, int statt)
{
    Rollen n = r;
    const auto liste = [&](std::vector<int> &l) {
        const auto it = statt ? std::find(l.begin(), l.end(), statt) : l.end();
        if (neu && enthaelt(l, neu))
            neu = 0;
        if (it != l.end() && neu)
            *it = neu;
        else if (it != l.end())
            l.erase(it);
        else if (neu)
            l.push_back(neu);
    };
    switch (rolle) {
    case Planrolle::Wertungsrichter: break;
    case Planrolle::Turnierleiter: n.turnierleiterId = neu; break;
    case Planrolle::Beisitzer: liste(n.beisitzerIds); break;
    case Planrolle::Chairperson: n.chairmanId = neu; break;
    case Planrolle::Protokoll: liste(n.protokollIds); break;
    case Planrolle::Musik: liste(n.musikIds); break;
    }
    return n;
}

bool rolleVorgesehen(const Turnier &t, Planrolle r)
{
    const Verband verband = verbandDesTurniers(t);
    switch (r) {
    case Planrolle::Turnierleiter: return verband == Verband::DTV || verband == Verband::TAF;
    case Planrolle::Beisitzer: return beisitzerVorgesehen(t);
    case Planrolle::Chairperson: return verband != Verband::TAF;
    case Planrolle::Wertungsrichter:
    case Planrolle::Protokoll:
    case Planrolle::Musik: break;
    }
    return true;
}

int kopiereTurnierleitung(Veranstaltung &v, int vonTurnier, const std::vector<int> &nachTurnieren, const std::vector<Planrolle> &rollen)
{
    const int zahl = static_cast<int>(v.turniere.size());
    if (vonTurnier < 0 || vonTurnier >= zahl)
        return 0;
    const Turnier &von = v.turniere[static_cast<size_t>(vonTurnier)];
    int geaendert = 0;
    for (int i : nachTurnieren) {
        if (i < 0 || i >= zahl || i == vonTurnier)
            continue;
        Turnier &nach = v.turniere[static_cast<size_t>(i)];
        if (turnierHatBegonnen(nach))
            continue;
        bool neu = false;
        for (const Planrolle r : rollen) {
            const std::vector<int> ids = eingeteilte(von, r);
            if (ids.empty() || !rolleVorgesehen(nach, r) || ids == eingeteilte(nach, r))
                continue;
            switch (r) {
            case Planrolle::Wertungsrichter: continue; // kopiereWertungsrichter
            case Planrolle::Turnierleiter: nach.rollen.turnierleiterId = ids.front(); break;
            case Planrolle::Beisitzer: nach.rollen.beisitzerIds = ids; break;
            case Planrolle::Chairperson: nach.rollen.chairmanId = ids.front(); break;
            case Planrolle::Protokoll: nach.rollen.protokollIds = ids; break;
            case Planrolle::Musik: nach.rollen.musikIds = ids; break;
            }
            neu = true;
        }
        geaendert += neu;
    }
    return geaendert;
}

static std::vector<std::string> ersatzbedenken(const Veranstaltung &v, const Veranstaltung &danach, const Personalplan &plan, int turnierId, int altId, int neuId)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == turnierId; });
    Ablaufkontext k;
    if ((k.wettbewerbsart = regelnDesTurniers(v, *t).wettbewerbsart(t->wettbewerbsart.empty() ? "Einzel" : t->wettbewerbsart)))
        k.sollWertungsrichter = k.wettbewerbsart->sollWertungsrichter(t->turnierform);
    std::vector<std::string> bedenken = verstoesseNachErsatz(v, *t, k, altId, neuId);
    for (const Eignungsbefund &b : plan.pruefe(danach.turniere[static_cast<std::size_t>(t - v.turniere.begin())], Planrolle::Wertungsrichter, neuId).befunde)
        if (b.stufe != Eignungsstufe::Passt && b.art != Eignungsbefund::Art::Regel)
            bedenken.push_back(b.text);
    return bedenken;
}

std::vector<Ersatzzeile> planeSammelersatz(const Veranstaltung &v, const std::string &tag, int altId, int neuId,
                                           const std::function<std::string(int)> &bearbeitetVon, const Lizenzquellen &quellen,
                                           const std::string &jetzt)
{
    std::vector<Ersatzzeile> l;
    if (altId <= 0 || neuId <= 0 || altId == neuId)
        return l;
    Veranstaltung danach = v; // mit allen Ersetzungen: Erst so fallen gleichzeitige Einsätze der neuen Person auf
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        const Turnier &t = v.turniere[i];
        if (t.datum.substr(0, 10) != tag || !enthaelt(t.wertungsrichterIds, altId) || fuehrendesTurnier(v, t)
            || t.ablauf.zustand == Ablaufzustand::Ausgefallen
            || t.ablauf.zustand == Ablaufzustand::Abgeschlossen) // vorbei: nichts zu ersetzen, nichts zu nennen
            continue;
        Ersatzzeile z;
        z.turnierId = t.id;
        if (turnierHatBegonnen(t))
            z.stand = Ersatzzeile::Stand::Begonnen;
        else if (z.rechner = bearbeitetVon ? bearbeitetVon(t.id) : std::string(); !z.rechner.empty())
            z.stand = Ersatzzeile::Stand::Gesperrt;
        else if (enthaelt(t.wertungsrichterIds, neuId))
            z.stand = Ersatzzeile::Stand::SchonImGericht;
        else
            danach.turniere[i].wertungsrichterIds = wertungsgerichtMit(v, t, neuId, altId);
        l.push_back(std::move(z));
    }
    const Personalplan plan(danach, quellen, jetzt);
    for (Ersatzzeile &z : l) {
        if (z.stand != Ersatzzeile::Stand::Uebernehmen)
            continue;
        z.bedenken = ersatzbedenken(v, danach, plan, z.turnierId, altId, neuId);
    }
    return l;
}

} // namespace tz

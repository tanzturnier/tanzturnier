#include "kern/checkin.h"
#include "kern/nachtrag.h"
#include "kern/aufstellung.h"
#include "kern/satz.h"

#include "kern/kombiniert.h"
#include "kern/sha256.h"
#include "kern/stammdaten.h"
#include "kern/startnummern.h"
#include "kern/ablauf.h"
#include "kern/startgeld.h"
#include "kern/regelfassung.h"
#include "kern/testmodus.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/startbuchpunkte.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <set>
#include <sstream>
#include <string_view>
#include <tuple>

namespace tz {

namespace {

std::string tagVon(const Turnier &t) { return t.datum.substr(0, std::min<std::size_t>(10, t.datum.size())); }

// Kleinbuchstaben für ASCII und die deutschen Umlaute (UTF-8).
std::string klein(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const std::pair<const char *, const char *> umlaute[] = {{"Ä", "ä"}, {"Ö", "ö"}, {"Ü", "ü"}};
    for (const auto &[gross, kl] : umlaute)
        for (std::size_t p = s.find(gross); p != std::string::npos; p = s.find(gross, p))
            s.replace(p, 2, kl);
    return s;
}

bool nurZiffern(const std::string &s)
{
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
}

std::string ohneLeer(const std::string &s)
{
    std::string r;
    for (char c : s)
        if (c != '*' && !std::isspace(static_cast<unsigned char>(c)))
            r += c;
    return r;
}

// Wörter für den Vergleich, wie am Terminal (server/checkinterminal.cpp): klein, ohne Akzente; „Müller“, „Mueller“ und
// „Muller“ gleich. Platzhalter und Satzzeichen trennen.
std::vector<std::string> suchwoerter(std::string text)
{
    for (const char *apostroph : {"'", "’", "`"}) // „OBrien“ findet „O'Brien“
        for (std::size_t p = 0; (p = text.find(apostroph, p)) != std::string::npos;)
            text.erase(p, std::string_view(apostroph).size());
    for (char &c : text)
        if (static_cast<unsigned char>(c) < 0x80 && !std::isalnum(static_cast<unsigned char>(c)))
            c = ' ';
    text = din5007(text);
    for (const char *umlaut : {"ae", "oe", "ue"})
        for (std::size_t p = text.find(umlaut); p != std::string::npos; p = text.find(umlaut, p + 1))
            text.erase(p + 1, 1);
    std::vector<std::string> r;
    std::istringstream strom(text);
    for (std::string w; strom >> w;)
        r.push_back(w);
    return r;
}

// Jedes eingegebene Wort muss vorkommen: im Nach- oder Teamnamen oder im Verein an beliebiger Stelle, im Vornamen am Anfang.
// 0 = passt nicht, 1 = allein mit dem Nach- oder Teamnamen, 2 = nur mit Vorname oder Verein.
int namePasst(const Starter &s, const std::vector<std::string> &eingabe)
{
    if (eingabe.empty())
        return 0;
    const auto nach = suchwoerter(s.partner.nachname + " " + s.partnerin.nachname + " " + s.teamname);
    const auto vor = suchwoerter(s.partner.vorname + " " + s.partnerin.vorname);
    const auto verein = suchwoerter(s.verein.name);
    int guete = 1;
    for (const std::string &e : eingabe) {
        const auto enthaelt = [&](const std::string &w) { return w.find(e) != std::string::npos; };
        if (std::any_of(nach.begin(), nach.end(), enthaelt))
            continue;
        if (std::none_of(vor.begin(), vor.end(), [&](const std::string &w) { return w.compare(0, e.size(), e) == 0; })
            && std::none_of(verein.begin(), verein.end(), enthaelt))
            return 0;
        guete = 2;
    }
    return guete;
}

// Höchstens ein Tippfehler: ein Buchstabe fehlt, ist zu viel, falsch oder mit dem nächsten vertauscht.
bool fastGleich(const std::string &a, const std::string &b)
{
    const std::string &kurz = a.size() <= b.size() ? a : b, &lang = a.size() <= b.size() ? b : a;
    if (lang.size() - kurz.size() > 1)
        return false;
    const std::size_t i = static_cast<std::size_t>(std::mismatch(kurz.begin(), kurz.end(), lang.begin()).first - kurz.begin());
    if (kurz.size() < lang.size())
        return kurz.compare(i, std::string::npos, lang, i + 1, std::string::npos) == 0;
    if (i == kurz.size() || kurz.compare(i + 1, std::string::npos, lang, i + 1, std::string::npos) == 0)
        return true;
    return i + 1 < kurz.size() && kurz[i] == lang[i + 1] && kurz[i + 1] == lang[i] && kurz.compare(i + 2, std::string::npos, lang, i + 2, std::string::npos) == 0;
}

// Wie namePasst, aber mit je einem Tippfehler in den Nach- und Teamnamen; kurze Wörter wären zu vielem ähnlich.
bool nameAehnlich(const Starter &s, const std::vector<std::string> &eingabe)
{
    constexpr std::size_t kBuchstabenMindestens = 4;
    const auto nach = suchwoerter(s.partner.nachname + " " + s.partnerin.nachname + " " + s.teamname);
    return std::all_of(eingabe.begin(), eingabe.end(), [&](const std::string &e) {
        return namePasst(s, {e}) || (e.size() >= kBuchstabenMindestens && std::any_of(nach.begin(), nach.end(), [&](const std::string &w) { return fastGleich(e, w); }));
    });
}

// Turnier-Indizes und Wertungsrichter des Tages: Wertungsgericht des Turniers
// und abweichende Besetzungen von Runden und Stichrunden.
std::vector<int> wrDesTurniers(const Turnier &t)
{
    std::set<int> ids(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end());
    for (const Runde &r : t.runden)
        ids.insert(r.wertungsrichterIds.begin(), r.wertungsrichterIds.end());
    for (const Stichrunde &r : t.stichrunden)
        ids.insert(r.wertungsrichterIds.begin(), r.wertungsrichterIds.end());
    return {ids.begin(), ids.end()};
}

const WrCheckin *wrEintrag(const Veranstaltung &v, int id, const std::string &tag)
{
    for (const WrCheckin &w : v.wrCheckin)
        if (w.wertungsrichterId == id && w.tag == tag)
            return &w;
    return nullptr;
}

bool idPasst(const Starter &s, const std::string &e)
{
    for (const std::string *id : {&s.partner.dtvId, &s.partner.wdsfId, &s.partnerin.dtvId, &s.partnerin.wdsfId, &s.paarId, &s.wdsfKennung})
        if (!id->empty() && klein(*id) == klein(e))
            return true;
    return false;
}

} // namespace

std::vector<std::string> turniertage(const Veranstaltung &v)
{
    std::set<std::string> tage;
    for (const Turnier &t : v.turniere)
        if (!t.datum.empty())
            tage.insert(tagVon(t));
    return {tage.begin(), tage.end()};
}

std::string checkinStarttag(const Veranstaltung &v, const std::string &heute)
{
    const auto tage = turniertage(v);
    if (tage.size() < 2)
        return {};
    if (std::find(tage.begin(), tage.end(), heute) != tage.end())
        return heute;
    return istTurniertag(v) ? aktuellerTag(v, heute) : std::string();
}

bool anwesendVorschlagen(const Veranstaltung &v, const Checkinbereich &b, const Turnier &t, const std::string &heute)
{
    const auto tage = turniertage(v);
    const std::string tag = tagVon(t);
    if (tage.size() < 2 || tag.empty() || tag == heute)
        return true;
    if (b.tag.empty() && b.turnier < 0)
        return false;
    return tag > heute || std::find(tage.begin(), tage.end(), heute) == tage.end();
}

std::vector<int> turniereImBereich(const Veranstaltung &v, const Checkinbereich &b)
{
    std::vector<int> r;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        if (b.turnier >= 0 ? i == b.turnier : (b.tag.empty() || t.datum.empty() || tagVon(t) == b.tag)) // ohne Datum: an jedem Tag
            r.push_back(i);
    }
    // Kombiniert: Die Meldungen zum Partner stehen im führenden Turnier.
    for (std::size_t i = 0, n = r.size(); i < n; ++i)
        if (const int ort = meldeortIndex(v, r[i]); std::find(r.begin(), r.end(), ort) == r.end())
            r.push_back(ort);
    return r;
}

namespace {

constexpr std::size_t kZusatz = 5;
constexpr char kZusatzzeichen[] = "BCDFGHJKLMNPQRSTVWX"; // Y und Z tauscht ein falsch eingestellter Scanner

std::string codezusatz(const Veranstaltung &v, char art, int id)
{
    if (v.checkin.codeSchluessel.empty())
        return {};
    const auto h = sha256(v.checkin.codeSchluessel + "|" + art + "|" + std::to_string(id));
    std::uint64_t zahl = 0;
    for (std::size_t i = 0; i < 8; ++i)
        zahl = (zahl << 8) | h[i];
    std::string z;
    for (std::size_t i = 0; i < kZusatz; ++i, zahl /= sizeof kZusatzzeichen - 1)
        z += kZusatzzeichen[zahl % (sizeof kZusatzzeichen - 1)];
    return z;
}

} // namespace

std::string checkincodeStarter(const Veranstaltung &v, int starterId)
{
    return "TZ-S-" + std::to_string(starterId) + codezusatz(v, 'S', starterId);
}
std::string checkincodeWertungsrichter(const Veranstaltung &v, int wertungsrichterId)
{
    return "TZ-W-" + std::to_string(wertungsrichterId) + codezusatz(v, 'W', wertungsrichterId);
}

Codepruefung pruefeCheckincode(const Veranstaltung &v, const Checkincode &c)
{
    if (c.zusatz.empty() || v.checkin.codeSchluessel.empty())
        return Codepruefung::OhneZusatz;
    return c.zusatz == codezusatz(v, c.art, c.id) ? Codepruefung::Gueltig : Codepruefung::Falsch;
}

Checkincode leseCheckincode(const std::string &eingabe)
{
    // „ß“ (UTF-8) wie ein Trenner behandeln, dann nur noch ASCII prüfen.
    std::string e;
    for (std::size_t i = 0; i < eingabe.size(); ++i) {
        if (eingabe.compare(i, 2, "\xC3\x9F") == 0) {
            e += '-';
            ++i;
        } else {
            e += static_cast<char>(std::toupper(static_cast<unsigned char>(eingabe[i])));
        }
    }
    while (!e.empty() && std::isspace(static_cast<unsigned char>(e.back())))
        e.pop_back();
    std::size_t p = 0;
    while (p < e.size() && std::isspace(static_cast<unsigned char>(e[p])))
        ++p;
    auto trenner = [&] {
        const std::size_t vorher = p;
        while (p < e.size() && !std::isalnum(static_cast<unsigned char>(e[p])) && !(static_cast<unsigned char>(e[p]) & 0x80))
            ++p;
        return p > vorher;
    };
    if (p + 2 > e.size() || e[p] != 'T' || (e[p + 1] != 'Z' && e[p + 1] != 'Y'))
        return {};
    p += 2;
    if (!trenner() || p >= e.size() || (e[p] != 'S' && e[p] != 'W'))
        return {};
    const char art = e[p++];
    if (!trenner())
        return {};
    const std::size_t ende = std::min(e.find_first_not_of("0123456789", p), e.size());
    const std::string ziffern = e.substr(p, ende - p), zusatz = e.substr(ende);
    if (!zusatz.empty() && (zusatz.size() != kZusatz || zusatz.find_first_not_of(kZusatzzeichen) != std::string::npos))
        return {};
    if (!nurZiffern(ziffern) || ziffern.size() > 9)
        return {};
    const int id = std::stoi(ziffern);
    if (id <= 0)
        return {};
    return {art, id, zusatz};
}

void sortiereTreffer(const Veranstaltung &v, std::vector<Checkintreffer> &treffer)
{
    const auto schluessel = [&](const Checkintreffer &t) {
        const Starter *s = findeStarter(v, t.starterId);
        return std::tuple(t.startnummern.empty() ? 0 : t.startnummern.front(), s ? static_cast<int>(s->art) : 0, t.starterId);
    };
    std::sort(treffer.begin(), treffer.end(),
              [&](const Checkintreffer &a, const Checkintreffer &b) { return schluessel(a) < schluessel(b); });
}

namespace {

void ordneNummern(std::vector<int> &nummern)
{
    std::sort(nummern.begin(), nummern.end());
    nummern.erase(std::unique(nummern.begin(), nummern.end()), nummern.end());
}

Checkintreffer wertungsrichterZumCode(const Veranstaltung &v, const Checkinbereich &b, int id)
{
    Checkintreffer tr;
    tr.perCode = true;
    tr.wertungsrichterId = id;
    const std::string tag = checkintag(v, b);
    bool eingesetzt = false;
    for (const WrCheckinzeile &z : wertungsrichterZumCheckin(v, tag))
        eingesetzt = eingesetzt || z.wertungsrichterId == id;
    if (tag.empty())
        tr.hinweis = satz("Für den Check-in der Wertungsrichter bitte einen Tag oder ein Turnier wählen.");
    else if (!eingesetzt)
        tr.hinweis = satz("Der Wertungsrichter ist an diesem Tag nicht eingesetzt.");
    return tr;
}

Checkintreffer starterZumCode(const Veranstaltung &v, const Checkinbereich &b, int id)
{
    Checkintreffer tr;
    tr.perCode = true;
    tr.starterId = id;
    for (const Checkinzeile &z : meldungenZumCheckin(v, b, id))
        tr.startnummern.push_back(z.startnummer);
    ordneNummern(tr.startnummern);
    if (tr.startnummern.empty())
        tr.hinweis = satz("Das Paar hat im gewählten Arbeitsbereich keine Meldung.");
    return tr;
}

// Gedruckter Code: genau dieser Treffer, unabhängig vom Bereich.
std::vector<Checkintreffer> trefferZumCode(const Veranstaltung &v, const Checkinbereich &b, const Checkincode &c)
{
    if (pruefeCheckincode(v, c) == Codepruefung::Falsch)
        return {};
    if (c.art != 'W')
        return findeStarter(v, c.id) ? std::vector<Checkintreffer>{starterZumCode(v, b, c.id)} : std::vector<Checkintreffer>{};
    const bool bekannt = std::any_of(v.wertungsrichter.begin(), v.wertungsrichter.end(), [&](const Wertungsrichter &w) { return w.id == c.id; });
    return bekannt ? std::vector<Checkintreffer>{wertungsrichterZumCode(v, b, c.id)} : std::vector<Checkintreffer>{};
}

// Suche nach Startnummer, Verbands-ID oder Namen
class Startersuche
{
public:
    Startersuche(const Veranstaltung &v, const Checkinbereich &b, const std::string &eingabe)
        : m_v(v), m_e(ohneLeer(eingabe)), m_worte(suchwoerter(eingabe)), m_turniere(turniereImBereich(v, b))
    {
        // Nummern, Verbands-IDs und verstümmelte Codes nie ungefähr nehmen.
        m_tolerant = !m_worte.empty() && std::none_of(m_e.begin(), m_e.end(), [](unsigned char c) { return std::isdigit(c); });
    }

    std::vector<Checkintreffer> suche()
    {
        for (const Starter &s : m_v.starter)
            pruefe(s);
        std::vector<Checkintreffer> treffer = std::move(m_treffer.empty() ? m_aehnliche : m_treffer);
        sortiereTreffer(m_v, treffer);
        // Die Eingabetaste öffnet den ersten Treffer: „Berg“ soll vor dem „TC Bergheim“ stehen.
        std::stable_partition(treffer.begin(), treffer.end(), [&](const Checkintreffer &t) { return !m_nebenbei.count(t.starterId); });
        return treffer;
    }

private:
    void pruefe(const Starter &s)
    {
        Checkintreffer tr;
        tr.starterId = s.id;
        for (int i : m_turniere) {
            const Meldung *m = meldungVon(m_v.turniere[static_cast<std::size_t>(i)], s.id);
            if (m && m->status != Meldestatus::Abgemeldet)
                tr.startnummern.push_back(m->startnummer);
        }
        if (tr.startnummern.empty())
            return;
        const bool passt = trifft(s, tr.startnummern);
        tr.aehnlich = !passt && m_tolerant && nameAehnlich(s, m_worte);
        if (!passt && !tr.aehnlich)
            return;
        ordneNummern(tr.startnummern);
        (passt ? m_treffer : m_aehnliche).push_back(tr);
    }

    bool trifft(const Starter &s, const std::vector<int> &nummern)
    {
        const bool ziffern = nurZiffern(m_e);
        if (ziffern && std::any_of(nummern.begin(), nummern.end(), [&](int nr) { return std::to_string(nr) == m_e; }))
            return true;
        if (idPasst(s, m_e))
            return true;
        const int guete = ziffern ? 0 : namePasst(s, m_worte);
        if (guete > 1)
            m_nebenbei.insert(s.id);
        return guete != 0;
    }

    const Veranstaltung &m_v;
    std::string m_e;
    std::vector<std::string> m_worte;
    std::vector<int> m_turniere;
    bool m_tolerant = false;
    std::set<int> m_nebenbei; // nur über Vorname oder Verein gefunden
    std::vector<Checkintreffer> m_treffer;
    std::vector<Checkintreffer> m_aehnliche;
};

} // namespace

std::vector<Checkintreffer> sucheZumCheckin(const Veranstaltung &v, const Checkinbereich &b, const std::string &eingabe)
{
    if (const Checkincode c = leseCheckincode(eingabe); c.art)
        return trefferZumCode(v, b, c);
    if (ohneLeer(eingabe).empty())
        return {};
    return Startersuche(v, b, eingabe).suche();
}

std::vector<Checkinzeile> meldungenZumCheckin(const Veranstaltung &v, const Checkinbereich &b, int starterId)
{
    std::vector<Checkinzeile> r;
    for (int i : turniereImBereich(v, b)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungVon(t, starterId);
        if (!m || m->status == Meldestatus::Abgemeldet)
            continue;
        r.push_back({i, m->startnummer, m->anwesenheit, m->status, !t.runden.empty(),
                     m->anwesenheit == Anwesenheit::Anwesend ? m->eingechecktUm : std::string(), !aenderungGesperrt(v, t).empty()});
    }
    return r;
}

std::string checkeEin(Veranstaltung &v, int turnier, int starterId, Anwesenheit a, const std::string &jetzt)
{
    if (turnier < 0 || turnier >= static_cast<int>(v.turniere.size()))
        return satz("Turnier nicht gefunden.");
    Meldung *m = meldungVon(v.turniere[static_cast<std::size_t>(turnier)], starterId);
    if (!m || m->status == Meldestatus::Abgemeldet)
        return satz("Das Paar ist zu diesem Turnier nicht gemeldet.");
    // Sonst gälte ein Teilnehmer in Bericht und ESV-Meldung nachträglich als nicht angetreten.
    if (const std::string grund = anwesenheitGesperrt(v, v.turniere[static_cast<std::size_t>(turnier)], starterId, a); !grund.empty())
        return grund;
    if (a == Anwesenheit::Anwesend && m->anwesenheit == Anwesenheit::FehltEntschuldigt && !v.checkin.entschuldigteEinchecken)
        return satz("Das Paar ist als entschuldigt vermerkt und lässt sich nicht direkt einchecken. War das ein Versehen: „offen“ wählen und speichern, danach „anwesend“.");
    if (a != Anwesenheit::Anwesend)
        m->eingechecktUm.clear();
    else if (m->anwesenheit != Anwesenheit::Anwesend)
        m->eingechecktUm = jetzt;
    m->anwesenheit = a;
    return {};
}

std::string uhrzeitAus(const std::string &iso)
{
    const std::size_t t = iso.find('T');
    if (t == std::string::npos || iso.size() < t + 6 || iso[t + 3] != ':')
        return {};
    return iso.substr(t + 1, 5);
}

// Für eine Nachmeldung zu spät: Das Paar stünde sonst gemeldet, aber ohne Platz im Ergebnis und in der ESV-Meldung.
std::string nachmeldungZuSpaet(const Veranstaltung &v, const Turnier &gemeldet)
{
    const Turnier *f = fuehrendesTurnier(v, gemeldet); // kombiniert: dort wird getanzt und gewertet
    const Turnier &t = f ? *f : gemeldet;
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return satz("Das Turnier ist abgeschlossen. Eine Nachmeldung ist nicht mehr möglich.");
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen)
        return satz("Das Turnier fällt aus. Eine Nachmeldung ist nicht möglich.");
    if (t.runden.size() > 1 || (!t.runden.empty() && erfassteWertungen(t.runden.front()) > 0))
        return satz("Das Turnier ist schon gewertet. Eine Nachmeldung kann nur noch die Turnierleitung entscheiden.");
    return {};
}

std::vector<int> nachmeldbareTurniere(const Veranstaltung &v, const Checkinbereich &b, int starterId)
{
    std::vector<int> r;
    for (int i : turniereImBereich(v, b)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungZu(v, t, starterId);
        // Formationen und andere Mannschaftsturniere stehen Paaren und Solisten nicht offen.
        const Starter *s = findeStarter(v, starterId);
        if (s && s->art != StarterArt::Team && starterartDesTurniers(t, regelnDesTurniers(v, t)) == StarterArt::Team)
            continue;
        if ((!m || m->status == Meldestatus::Abgemeldet) && nachmeldungZuSpaet(v, t).empty()
            && kombinationSperrtMeldung(v, t, starterId).empty())
            r.push_back(i);
    }
    return r;
}

std::vector<std::string> nachmeldeBedenken(const Veranstaltung &v, int turnier, int starterId, Sonderstart art)
{
    std::vector<std::string> l;
    const Starter *s = findeStarter(v, starterId);
    if (!s || art != Sonderstart::Keine || istEquality(*s) || turnier < 0 || turnier >= static_cast<int>(v.turniere.size()))
        return l;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    if (verbandDesTurniers(t) != Verband::DTV) // TAF, JMC und WDSF stufen anders ein: keine Rückfrage
        return l;
    const Doppelstartbefund d = pruefeDoppelstart(v, t, *s);
    if (d.doppelstart()) {
        l.push_back(d.satz);
        l.insert(l.end(), d.klasse.begin(), d.klasse.end());
        return l;
    }
    if (const Startbuchstand *st = einstufungZurTurnierart(*s, t)) {
        if (t.startklasse.size() == 1 && st->startklasse.size() == 1 && st->startklasse != t.startklasse)
            l.push_back(satz("Im Startbuch steht Klasse %1, das Turnier ist Klasse %2.", st->startklasse, t.startklasse));
        return l;
    }
    std::string gruppe, klasse; // einer bisherigen Meldung derselben Turnierart
    for (const Turnier &x : v.turniere) {
        const Meldung *m = meldungVon(x, starterId);
        if (!m || m->status == Meldestatus::Abgemeldet || x.turnierart != t.turnierart)
            continue;
        if (startgruppeKurz(x.startgruppe) == startgruppeKurz(t.startgruppe) && x.startklasse == t.startklasse)
            return {}; // dieselbe Einstufung wie eine bisherige Meldung
        gruppe = x.startgruppe;
        klasse = x.startklasse;
    }
    if (!gruppe.empty() && !t.startgruppe.empty() && startgruppeKurz(gruppe) != startgruppeKurz(t.startgruppe))
        l.push_back(satz("Bisher in der Startgruppe %1 gemeldet, dieses Turnier ist %2.", gruppe, t.startgruppe));
    else if (klasse.size() == 1 && t.startklasse.size() == 1 && klasse != t.startklasse)
        l.push_back(satz("Bisher in der Klasse %1 gemeldet, dieses Turnier ist Klasse %2.", klasse, t.startklasse));
    return l;
}

int meldeNachImCheckin(Veranstaltung &v, int turnier, int starterId, std::string *fehler, const std::string &jetzt, Sonderstart art)
{
    auto fehlt = [&](const std::string &text) {
        if (fehler)
            *fehler = text;
        return 0;
    };
    if (v.checkin.nachmeldung == Nachmeldemodus::NichtErlauben)
        return fehlt(satz("Nachmeldungen sind in den Check-in-Einstellungen nicht erlaubt."));
    if (turnier < 0 || turnier >= static_cast<int>(v.turniere.size()) || !findeStarter(v, starterId))
        return fehlt(satz("Turnier oder Starter nicht gefunden."));
    Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    if (const Meldung *m = meldungZu(v, t, starterId); m && m->status != Meldestatus::Abgemeldet)
        return fehlt(satz("Das Paar ist zu diesem Turnier schon gemeldet."));
    if (const std::string grund = nachmeldungZuSpaet(v, t); !grund.empty())
        return fehlt(grund);
    if (const std::string grund = nachmeldungGesperrt(v, t, starterId, art); !grund.empty())
        return fehlt(grund);
    Meldung &m = melde(v, t, starterId);
    m.status = Meldestatus::Nachgemeldet;
    m.sonderstart = art;
    merkeNachmeldung(t, m);
    m.anwesenheit = v.checkin.nachmeldung == Nachmeldemodus::DirektEinchecken ? Anwesenheit::Anwesend : Anwesenheit::Offen;
    m.eingechecktUm = m.anwesenheit == Anwesenheit::Anwesend ? jetzt : std::string();
    return m.startnummer;
}

std::string nachmeldungRuecknahmeGesperrt(const Veranstaltung &v, int turnier, int starterId)
{
    if (turnier < 0 || turnier >= static_cast<int>(v.turniere.size()))
        return satz("Turnier nicht gefunden.");
    const Turnier &gemeldet = v.turniere[static_cast<std::size_t>(turnier)];
    const Meldung *m = meldungZu(v, gemeldet, starterId);
    if (!m || m->status != Meldestatus::Nachgemeldet)
        return satz("Nur eine Nachmeldung lässt sich am Check-in zurücknehmen.");
    const Turnier &t = v.turniere[static_cast<std::size_t>(meldeortIndex(v, turnier))];
    if (std::string grund = teilnahmeGesperrt(v, t, starterId); !grund.empty())
        return grund;
    if (!t.runden.empty())
        return satz("Die erste Runde ist schon angelegt. Bitte bei der Turnierleitung abmelden.");
    // Bezahltes ist den Turnieren nur der Reihe nach zugeteilt. Gesperrt ist erst, was ohne diese Meldung überzahlt wäre.
    const StartgeldStarter geld = startgeldDesStarters(v, starterId);
    for (const StartgeldMeldung &x : geld.meldungen)
        if (x.gemeldetIn >= 0 && &v.turniere[static_cast<std::size_t>(x.gemeldetIn)] == &t && x.soll > 0 && geld.bezahlt > geld.soll - x.soll)
            return satz("Für diese Nachmeldung ist schon bezahlt. Bitte zuerst an der Kasse die Zahlung zurücknehmen (Erstattung).");
    return {};
}

std::string nimmNachmeldungZurueck(Veranstaltung &v, int turnier, int starterId, const std::string &jetzt)
{
    if (std::string grund = nachmeldungRuecknahmeGesperrt(v, turnier, starterId); !grund.empty())
        return grund;
    Turnier &t = meldeort(v, v.turniere[static_cast<std::size_t>(turnier)]);
    const int nummer = meldungVon(t, starterId)->startnummer;
    if (!meldeAb(v, t, starterId))
        return satz("Nur eine Nachmeldung lässt sich am Check-in zurücknehmen.");
    vermerke(t, jetzt, "Nachmeldung", satz("Nachmeldung von Nr. %1 am Check-in zurückgenommen.", std::to_string(nummer)));
    return {};
}

// --- Buchung über das Netz ----------------------------------------------------

namespace {

using Buchungsende = std::optional<std::string>; // gesetzt: Die Buchung endet hier mit dieser Meldung.

Buchungsende bucheNachmeldung(Veranstaltung &v, int turnier, const Meldung *m, const Checkinbuchung &b, const Checkinbuchung::Eintrag &e)
{
    if (m && m->status != Meldestatus::Abgemeldet)
        return {}; // schon da: doppelt gesendet oder anderswo nachgemeldet
    std::string fehler;
    if (meldeNachImCheckin(v, turnier, b.starterId, &fehler, b.zeitpunkt, e.sonderstart) == 0)
        return fehler;
    return {};
}

Buchungsende bucheEintrag(Veranstaltung &v, const Checkinbuchung &b, const Checkinbuchung::Eintrag &e)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == e.turnierId; });
    if (t == v.turniere.end())
        return satz("Turnier nicht gefunden.");
    // Ein Rechner mit älterem Programmstand nennt auch für die Anwesenheit das Partnerturnier.
    const int gemeldet = static_cast<int>(t - v.turniere.begin());
    if (e.ruecknahme) {
        if (!meldungZu(v, *t, b.starterId))
            return {}; // schon zurückgenommen
        std::string grund = nimmNachmeldungZurueck(v, gemeldet, b.starterId, b.zeitpunkt);
        return grund.empty() ? Buchungsende{} : Buchungsende{std::move(grund)};
    }
    if (e.nachmeldung)
        return bucheNachmeldung(v, gemeldet, meldungZu(v, *t, b.starterId), b, e);
    const int i = meldungVon(*t, b.starterId) ? gemeldet : meldeortIndex(v, gemeldet);
    const Meldung *m = meldungVon(v.turniere[static_cast<std::size_t>(i)], b.starterId);
    if (m && m->anwesenheit != e.vorher && m->anwesenheit != e.neu)
        return satz("Der Check-in wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
    std::string fehler = checkeEin(v, i, b.starterId, e.neu, b.zeitpunkt);
    return fehler.empty() ? Buchungsende{} : Buchungsende{std::move(fehler)};
}

Buchungsende bucheStartbuch(Starter &s, const Checkinbuchung &b)
{
    for (std::size_t i = 0; i < b.startbuch.size(); ++i) {
        if (i < b.startbuchVorher.size() && !startbuchUnveraendert(s, b.startbuchVorher[i], b.startbuch[i]))
            return satz("Der Stand des Startbuchs wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
        trageStartbuchEin(s, b.startbuch[i]);
    }
    return {};
}

} // namespace

std::string bucheCheckin(Veranstaltung &v, const Checkinbuchung &b)
{
    if (b.wertungsrichterId > 0) {
        const WrAnwesenheit ist = wrAnwesenheit(v, b.wertungsrichterId, b.tag);
        if (ist != b.wrVorher && ist != b.wrNeu)
            return satz("Der Check-in wurde inzwischen an einem anderen Rechner geändert. Bitte das Fenster schließen, neu öffnen und den Stand prüfen.");
        return checkeWrEin(v, b.wertungsrichterId, b.tag, b.wrNeu, b.zeitpunkt);
    }
    if (b.starterId <= 0 || b.eintraege.empty())
        return satz("Die Check-in-Buchung ist nicht lesbar.");
    Veranstaltung kandidat = v;
    for (const Checkinbuchung::Eintrag &e : b.eintraege)
        if (const Buchungsende ende = bucheEintrag(kandidat, b, e))
            return *ende;
    if (Starter *s = findeStarter(kandidat, b.starterId))
        if (const Buchungsende ende = bucheStartbuch(*s, b))
            return *ende;
    v = std::move(kandidat);
    return {};
}

bool trageCheckinEin(Turnier &t, const Checkinbuchung &b)
{
    for (const Checkinbuchung::Eintrag &e : b.eintraege) {
        if (e.turnierId != t.id || e.nachmeldung || e.ruecknahme)
            continue;
        Meldung *m = meldungVon(t, b.starterId);
        if (!m || m->status == Meldestatus::Abgemeldet || m->anwesenheit == e.neu)
            return false;
        // Gebucht, bevor hier bekannt war, dass die Runde begonnen hat: Wer tanzt, fehlt nicht (wie anwesenheitGesperrt).
        if (e.neu != Anwesenheit::Anwesend && startet(*m) && begonneneRundeMit(t, b.starterId) >= 0)
            return false;
        m->anwesenheit = e.neu;
        m->eingechecktUm = e.neu == Anwesenheit::Anwesend ? b.zeitpunkt : std::string();
        return true;
    }
    return false;
}

// --- Wertungsrichter ---------------------------------------------------------

std::string checkintag(const Veranstaltung &v, const Checkinbereich &b)
{
    if (b.turnier >= 0 && b.turnier < static_cast<int>(v.turniere.size()))
        return tagVon(v.turniere[static_cast<std::size_t>(b.turnier)]);
    if (!b.tag.empty())
        return b.tag;
    const auto tage = turniertage(v);
    return tage.size() == 1 ? tage.front() : std::string();
}

std::vector<WrCheckinzeile> wertungsrichterZumCheckin(const Veranstaltung &v, const std::string &tag)
{
    std::vector<WrCheckinzeile> r;
    if (tag.empty())
        return r;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        if (!t.datum.empty() && tagVon(t) != tag)
            continue;
        for (int id : wrDesTurniers(t)) {
            if (!findeWertungsrichter(v, id))
                continue;
            auto z = std::find_if(r.begin(), r.end(), [id](const WrCheckinzeile &x) { return x.wertungsrichterId == id; });
            if (z == r.end()) {
                WrCheckinzeile neu;
                neu.wertungsrichterId = id;
                neu.zustand = wrAnwesenheit(v, id, tag, &neu.seit);
                r.push_back(neu);
                z = r.end() - 1;
            }
            z->turniere.push_back(i);
        }
    }
    auto kennung = [&](int id) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        return w ? w->kennung : std::string();
    };
    std::sort(r.begin(), r.end(), [&](const WrCheckinzeile &a, const WrCheckinzeile &c) {
        const std::string ka = kennung(a.wertungsrichterId), kc = kennung(c.wertungsrichterId);
        // „B“ vor „AA“: erst Länge, dann Buchstaben
        if (ka.size() != kc.size())
            return ka.size() < kc.size();
        return ka != kc ? ka < kc : a.wertungsrichterId < c.wertungsrichterId;
    });
    return r;
}

WrAnwesenheit wrAnwesenheit(const Veranstaltung &v, int wertungsrichterId, const std::string &tag, std::string *seit)
{
    const WrCheckin *w = wrEintrag(v, wertungsrichterId, tag);
    if (seit)
        *seit = w && w->zustand == WrAnwesenheit::Anwesend ? w->seit : std::string();
    return w ? w->zustand : WrAnwesenheit::Offen;
}

std::string checkeWrEin(Veranstaltung &v, int wertungsrichterId, const std::string &tag, WrAnwesenheit z,
                        const std::string &jetzt)
{
    if (tag.empty())
        return satz("Für den Check-in der Wertungsrichter bitte einen Tag oder ein Turnier wählen.");
    if (!findeWertungsrichter(v, wertungsrichterId))
        return satz("Wertungsrichter nicht gefunden.");
    auto w = std::find_if(v.wrCheckin.begin(), v.wrCheckin.end(),
                          [&](const WrCheckin &x) { return x.wertungsrichterId == wertungsrichterId && x.tag == tag; });
    if (w == v.wrCheckin.end()) {
        v.wrCheckin.push_back({wertungsrichterId, tag, WrAnwesenheit::Offen, {}});
        w = v.wrCheckin.end() - 1;
    }
    if (z != WrAnwesenheit::Anwesend)
        w->seit.clear();
    else if (w->zustand != WrAnwesenheit::Anwesend)
        w->seit = jetzt;
    w->zustand = z;
    return {};
}

WrZusammenfassung wrZusammenfassung(const Veranstaltung &v, const std::string &tag, int turnier)
{
    WrZusammenfassung s;
    for (const WrCheckinzeile &z : wertungsrichterZumCheckin(v, tag)) {
        if (turnier >= 0 && std::find(z.turniere.begin(), z.turniere.end(), turnier) == z.turniere.end())
            continue;
        ++s.gesamt;
        s.anwesend += z.zustand == WrAnwesenheit::Anwesend;
        s.abgemeldet += z.zustand == WrAnwesenheit::Abgemeldet;
    }
    return s;
}

std::vector<int> sucheWrZumCheckin(const Veranstaltung &v, const std::string &tag, const std::string &eingabe)
{
    const std::string e = klein(ohneLeer(eingabe));
    std::vector<int> r;
    std::vector<int> genau;   // Kennbuchstabe stimmt genau: geht dem Namensteil vor
    for (const WrCheckinzeile &z : wertungsrichterZumCheckin(v, tag)) {
        const Wertungsrichter *w = findeWertungsrichter(v, z.wertungsrichterId);
        if (!e.empty()) {
            if (!w)
                continue;
            if (klein(w->kennung) == e)
                genau.push_back(z.wertungsrichterId);
            // Name ohne Leerzeichen vergleichen, wie die Eingabe
            const bool passt = klein(w->kennung) == e || klein(ohneLeer(w->name)).find(e) != std::string::npos;
            if (!passt)
                continue;
        }
        r.push_back(z.wertungsrichterId);
    }
    return genau.empty() ? r : genau;
}

bool wrCheckinGenutzt(const Veranstaltung &v, const Turnier &t)
{
    const std::string tag = tagVon(t);
    return tag.empty() || std::any_of(v.wrCheckin.begin(), v.wrCheckin.end(), [&](const WrCheckin &w) {
               return w.tag == tag && w.zustand != WrAnwesenheit::Offen;
           });
}

std::string wrAnwesenheitsHinweis(const Veranstaltung &v, const Turnier &t, const std::vector<int> &wertungsrichterIds)
{
    const std::string tag = tagVon(t);
    if (tag.empty())
        return {};
    if (!wrCheckinGenutzt(v, t))
        return {};
    // Abgemeldete brauchen Ersatz, auf die übrigen kann man noch warten.
    std::string fehlen, abgemeldet;
    for (int id : wertungsrichterIds) {
        const WrAnwesenheit z = wrAnwesenheit(v, id, tag);
        if (z == WrAnwesenheit::Anwesend)
            continue;
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        std::string &l = z == WrAnwesenheit::Abgemeldet ? abgemeldet : fehlen;
        l += (l.empty() ? "" : ", ") + (w ? w->kennung + " " + w->name : std::to_string(id));
    }
    std::string h;
    if (!abgemeldet.empty())
        h = satz("Als abgemeldet vermerkt (Wertungsrichter): %1.", abgemeldet);
    if (!fehlen.empty())
        h += (h.empty() ? "" : " ") + satz("Noch nicht als anwesend eingecheckt (Wertungsrichter): %1.", fehlen);
    return h;
}

} // namespace tz

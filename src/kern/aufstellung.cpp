#include "kern/aufstellung.h"

#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <optional>
#include <set>

namespace tz {

bool hatAufstellung(const Turnier &t)
{
    return t.wettbewerbsart == "Formation" || t.wettbewerbsart == "Solo-Formation" || t.wettbewerbsart == "FormationJMC" || t.wettbewerbsart == "SmallGroup"
           || t.wettbewerbsart.ends_with(" Team"); // WDSF Synchro und Choreographic
}

std::string aktivenschluessel(const Aktiver &a)
{
    if (!a.person.dtvId.empty())
        return a.person.dtvId;
    // Von Hand und von der WDSF: Die MIN trennt Namensgleiche. Bei Aktiven der ESV bleibt es beim Namen (ältere Dateien).
    return a.vonHand && !a.person.wdsfId.empty() ? a.person.wdsfId : a.person.nachname + ", " + a.person.vorname;
}

std::string aktiverText(const Aktiver &a)
{
    std::string s = a.person.nachname + ", " + a.person.vorname;
    if (!a.nationalitaet.empty())
        s += " / " + a.nationalitaet;
    if (!a.geschlecht.empty())
        s += " (" + a.geschlecht + ")";
    return s;
}

std::string din5007(const std::string &text)
{
    // Umlaute nach Variante 2 (Namenslisten); übrige Buchstaben mit Zeichen zählen wie der Grundbuchstabe.
    static const std::pair<const char *, const char *> tabelle[] = {
        {"ä", "ae"}, {"Ä", "ae"}, {"ö", "oe"}, {"Ö", "oe"}, {"ü", "ue"}, {"Ü", "ue"}, {"ß", "ss"}, {"ẞ", "ss"}, {"æ", "ae"}, {"Æ", "ae"},
        {"œ", "oe"}, {"Œ", "oe"}, {"á", "a"}, {"à", "a"}, {"â", "a"}, {"ã", "a"}, {"å", "a"}, {"ā", "a"}, {"ă", "a"}, {"ą", "a"}, {"Á", "a"},
        {"À", "a"}, {"Â", "a"}, {"Å", "a"}, {"Ą", "a"}, {"ç", "c"}, {"ć", "c"}, {"č", "c"}, {"Ç", "c"}, {"Ć", "c"}, {"Č", "c"}, {"ď", "d"},
        {"đ", "d"}, {"Ď", "d"}, {"Đ", "d"}, {"é", "e"}, {"è", "e"}, {"ê", "e"}, {"ë", "e"}, {"ē", "e"}, {"ė", "e"}, {"ę", "e"}, {"ě", "e"},
        {"É", "e"}, {"È", "e"}, {"Ê", "e"}, {"Ë", "e"}, {"Ę", "e"}, {"Ě", "e"}, {"ğ", "g"}, {"Ğ", "g"}, {"í", "i"}, {"ì", "i"}, {"î", "i"},
        {"ï", "i"}, {"ī", "i"}, {"ı", "i"}, {"Í", "i"}, {"Î", "i"}, {"İ", "i"}, {"ł", "l"}, {"ľ", "l"}, {"Ł", "l"}, {"Ľ", "l"}, {"ñ", "n"},
        {"ń", "n"}, {"ň", "n"}, {"Ñ", "n"}, {"Ń", "n"}, {"Ň", "n"}, {"ó", "o"}, {"ò", "o"}, {"ô", "o"}, {"õ", "o"}, {"ø", "o"}, {"ő", "o"},
        {"Ó", "o"}, {"Ô", "o"}, {"Ø", "o"}, {"Ő", "o"}, {"ř", "r"}, {"Ř", "r"}, {"ś", "s"}, {"š", "s"}, {"ş", "s"}, {"ș", "s"}, {"Ś", "s"},
        {"Š", "s"}, {"Ş", "s"}, {"Ș", "s"}, {"ť", "t"}, {"ţ", "t"}, {"ț", "t"}, {"Ť", "t"}, {"Ț", "t"}, {"ú", "u"}, {"ù", "u"}, {"û", "u"},
        {"ū", "u"}, {"ů", "u"}, {"ű", "u"}, {"Ú", "u"}, {"Û", "u"}, {"Ů", "u"}, {"Ű", "u"}, {"ý", "y"}, {"ÿ", "y"}, {"Ý", "y"}, {"ź", "z"},
        {"ż", "z"}, {"ž", "z"}, {"Ź", "z"}, {"Ż", "z"}, {"Ž", "z"}};
    std::string aus;
    for (std::size_t i = 0; i < text.size();) {
        const auto *t = std::find_if(std::begin(tabelle), std::end(tabelle),
                                     [&](const auto &x) { return text.compare(i, std::char_traits<char>::length(x.first), x.first) == 0; });
        if (t != std::end(tabelle)) {
            aus += t->second;
            i += std::char_traits<char>::length(t->first);
        } else {
            const char c = text[i++];
            if (c != '-' && c != '\'' && c != '.')
                aus += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        }
    }
    return aus;
}

std::vector<const Aktiver *> sortierteAktive(const Starter &s)
{
    std::vector<const Aktiver *> r;
    for (const Aktiver &a : s.aufstellung)
        r.push_back(&a);
    const auto schluessel = [](const Aktiver *a) { return std::pair{din5007(a->person.nachname), din5007(a->person.vorname)}; };
    std::stable_sort(r.begin(), r.end(), [&](const Aktiver *a, const Aktiver *b) { return schluessel(a) < schluessel(b); });
    return r;
}

std::vector<std::string> startende(const Turnier &t, int runde, const Starter &s)
{
    for (int i = std::min(runde, static_cast<int>(t.runden.size()) - 1); i >= 0; --i)
        for (const Rundenaufstellung &a : t.runden[static_cast<std::size_t>(i)].aufstellungen)
            if (a.starterId == s.id)
                return a.aktive;
    std::vector<std::string> r;
    for (const Aktiver &a : s.aufstellung)
        if (a.startet)
            r.push_back(aktivenschluessel(a));
    return r;
}

void setzeStartende(Veranstaltung &v, Turnier &t, int runde, int starterId, const std::vector<std::string> &aktive)
{
    Starter *s = findeStarter(v, starterId);
    if (!s || runde < 0)
        return;
    const auto dabei = [&](const Aktiver &a) { return std::find(aktive.begin(), aktive.end(), aktivenschluessel(a)) != aktive.end(); };
    if (runde >= static_cast<int>(t.runden.size())) {
        if (t.runden.empty())
            for (Aktiver &a : s->aufstellung)
                a.startet = dabei(a);
        return;
    }
    std::vector<std::string> r;
    for (const Aktiver &a : s->aufstellung)
        if (dabei(a))
            r.push_back(aktivenschluessel(a));
    auto &liste = t.runden[static_cast<std::size_t>(runde)].aufstellungen;
    const auto da = std::find_if(liste.begin(), liste.end(), [&](const Rundenaufstellung &a) { return a.starterId == starterId; });
    if (da != liste.end())
        da->aktive = r;
    else
        liste.push_back({starterId, r});
}

void berichtigeStartende(Veranstaltung &v, Turnier &t, int runde, int starterId, const std::vector<std::string> &aktive)
{
    if (const Starter *s = findeStarter(v, starterId); s && runde >= 0 && runde + 1 < static_cast<int>(t.runden.size())) {
        const auto &folge = t.runden[static_cast<std::size_t>(runde) + 1].aufstellungen;
        const bool eigene = std::any_of(folge.begin(), folge.end(), [&](const Rundenaufstellung &a) { return a.starterId == starterId; });
        if (const auto bisher = startende(t, runde + 1, *s); !eigene && !bisher.empty())
            setzeStartende(v, t, runde + 1, starterId, bisher);
    }
    setzeStartende(v, t, runde, starterId, aktive);
}

bool aktiveBearbeitbar(const Starter &s)
{
    return s.art == StarterArt::Team
           && (!s.ausEsv || std::all_of(s.aufstellung.begin(), s.aufstellung.end(), [](const Aktiver &a) { return a.vonHand; }));
}

namespace {

template <class L> auto findeAktiven(L &aufstellung, const std::string &schluessel)
{
    return std::find_if(aufstellung.begin(), aufstellung.end(), [&](const Aktiver &x) { return aktivenschluessel(x) == schluessel; });
}

bool hatGetanzt(const Turnier &t, const Starter &s, const std::string &schluessel)
{
    if (std::none_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return m.starterId == s.id; }))
        return false;
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        if (const auto l = startende(t, static_cast<int>(i), s); std::find(l.begin(), l.end(), schluessel) != l.end())
            return true;
    return false;
}

Aktivenfehler entferneAktiven(Veranstaltung &v, Starter &s, const std::string &schluessel)
{
    if (std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return hatGetanzt(t, s, schluessel); }))
        return Aktivenfehler::HatGetanzt;
    for (Turnier &t : v.turniere)
        for (Rundenaufstellung &x : t.ersatzleute)
            if (x.starterId == s.id)
                std::erase(x.aktive, schluessel);
    s.aufstellung.erase(findeAktiven(s.aufstellung, schluessel));
    return Aktivenfehler::Keiner;
}

// Der Schlüssel hängt an Namen und Nummer: auch in den Aufstellungen und bei den Ersatzleuten ändern.
void ersetzeSchluessel(Veranstaltung &v, int starterId, const std::string &alt, const std::string &neu)
{
    const auto umbenennen = [&](std::vector<Rundenaufstellung> &l) {
        for (Rundenaufstellung &x : l)
            if (x.starterId == starterId)
                std::replace(x.aktive.begin(), x.aktive.end(), alt, neu);
    };
    for (Turnier &t : v.turniere) {
        umbenennen(t.ersatzleute);
        for (Runde &r : t.runden)
            umbenennen(r.aufstellungen);
    }
}

} // namespace

Aktivenfehler aendereAktive(Veranstaltung &v, const Aktivenaenderung &a)
{
    Starter *s = findeStarter(v, a.starterId);
    if (!s || !aktiveBearbeitbar(*s))
        return Aktivenfehler::NichtBearbeitbar;
    const auto alt = a.alt.empty() ? s->aufstellung.end() : findeAktiven(s->aufstellung, a.alt);
    if (!a.alt.empty() && alt == s->aufstellung.end())
        return Aktivenfehler::Unbekannt;
    if (!a.neu)
        return a.alt.empty() ? Aktivenfehler::Unbekannt : entferneAktiven(v, *s, a.alt);
    Aktiver neu = *a.neu;
    neu.vonHand = true;
    if (neu.person.nachname.empty() || neu.person.vorname.empty())
        return Aktivenfehler::NameFehlt;
    const std::string schluessel = aktivenschluessel(neu);
    if (const auto da = findeAktiven(s->aufstellung, schluessel); da != s->aufstellung.end() && da != alt)
        return Aktivenfehler::Doppelt;
    if (a.alt.empty()) {
        neu.startet = false; // aufgestellt wird je Runde
        s->aufstellung.push_back(neu);
        return Aktivenfehler::Keiner;
    }
    neu.startet = alt->startet;
    *alt = neu;
    ersetzeSchluessel(v, s->id, a.alt, schluessel);
    return Aktivenfehler::Keiner;
}

void merkeAenderung(Teamaenderung &t, const Teamaenderung &spaeter)
{
    t.startende = t.startende || spaeter.startende;
    t.vorher.insert(t.vorher.end(), spaeter.vorher.begin(), spaeter.vorher.end()); // die erste kann dort schon angekommen sein
    for (const Aktivenwechsel &w : spaeter.aktive) {
        const auto hat = [](const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); };
        const auto da = std::find_if(t.aktive.begin(), t.aktive.end(), [&](const Aktivenwechsel &x) { return !x.jetzt.empty() && hat(w.frueher, x.jetzt); });
        if (da == t.aktive.end()) {
            t.aktive.push_back(w);
            continue;
        }
        for (const std::string &f : w.frueher)
            if (!hat(da->frueher, f))
                da->frueher.push_back(f);
        da->jetzt = w.jetzt;
    }
}

void merkeAenderung(Teamaenderung &t, const Aktivenaenderung &a)
{
    Aktivenwechsel w;
    w.neu = a.alt.empty();
    if (!a.alt.empty())
        w.frueher = {a.alt};
    if (a.neu) {
        Aktiver neu = *a.neu;
        neu.vonHand = true; // wie in aendereAktive
        w.jetzt = aktivenschluessel(neu);
    }
    merkeAenderung(t, Teamaenderung{{w}, false, {}});
}

namespace {

// Unter welchem Schlüssel der Aktive hier steht; leer = nicht (mehr) eingetragen.
std::string hiesigerSchluessel(const Starter &s, const Aktivenwechsel &w)
{
    const auto da = [&s](const std::string &schluessel) { return findeAktiven(s.aufstellung, schluessel) != s.aufstellung.end(); };
    if (!w.jetzt.empty() && da(w.jetzt))
        return w.jetzt; // schon eingetragen, etwa beim zweiten Mal
    const auto f = std::find_if(w.frueher.begin(), w.frueher.end(), da);
    return f == w.frueher.end() ? std::string() : *f;
}

// Liefert, was offen bleibt.
std::optional<std::string> uebernimmWechsel(Veranstaltung &v, const Starter &s, const Starter &von, const Aktivenwechsel &w)
{
    Aktivenaenderung x{s.id, hiesigerSchluessel(s, w), {}};
    if (w.jetzt.empty()) {
        if (x.alt.empty())
            return {}; // schon entfernt
    } else {
        const auto neu = findeAktiven(von.aufstellung, w.jetzt);
        if (neu == von.aufstellung.end())
            return w.jetzt;
        if (x.alt.empty() && !w.frueher.empty() && !w.neu) // dort entfernt oder anders berichtigt
            return aktiverText(*neu);
        x.neu = *neu;
    }
    if (aendereAktive(v, x) == Aktivenfehler::Keiner)
        return {};
    return x.neu ? aktiverText(*x.neu) : x.alt;
}

// Steht die Auswahl `hier` noch so wie in `vorher`, mit den Schlüsseln nach der Berichtigung?
bool auswahlWieVorher(const std::set<std::string> &hier, const std::vector<std::string> &l, const std::vector<Aktivenwechsel> &wechsel)
{
    std::set<std::string> vorher(l.begin(), l.end());
    for (const Aktivenwechsel &w : wechsel)
        for (const std::string &f : w.frueher)
            if (f != w.jetzt && vorher.erase(f) && !w.jetzt.empty())
                vorher.insert(w.jetzt);
    return hier == vorher;
}

void uebernimmStartende(Starter &s, const Starter &von, const Teamaenderung &a, std::vector<std::string> &offen)
{
    const auto menge = [](const std::vector<std::string> &l) { return std::set<std::string>(l.begin(), l.end()); };
    const std::set<std::string> hier = menge(aufgestellte(s)), soll = menge(aufgestellte(von));
    if (!a.vorher.empty() && hier != soll
        && std::none_of(a.vorher.begin(), a.vorher.end(), [&](const auto &l) { return auswahlWieVorher(hier, l, a.aktive); })) {
        offen.push_back(satz("Auswahl der Startenden (hier inzwischen anders)"));
        return;
    }
    for (const Aktiver &y : von.aufstellung) {
        const auto da = findeAktiven(s.aufstellung, aktivenschluessel(y));
        if (da != s.aufstellung.end())
            da->startet = y.startet;
        else if (y.startet && std::find(offen.begin(), offen.end(), aktiverText(y)) == offen.end())
            offen.push_back(aktiverText(y));
    }
}

} // namespace

std::vector<std::string> uebernimmTeamaenderung(Veranstaltung &v, const Starter &von, const Teamaenderung &a)
{
    std::vector<std::string> offen;
    Starter *s = findeStarter(v, von.id);
    if (!s)
        return {von.teamname};
    for (const Aktivenwechsel &w : a.aktive)
        if (const std::optional<std::string> x = uebernimmWechsel(v, *s, von, w))
            offen.push_back(*x);
    if (a.startende)
        uebernimmStartende(*s, von, a, offen);
    return offen;
}

std::vector<std::string> aufgestellte(const Starter &s)
{
    std::vector<std::string> l;
    for (const Aktiver &a : s.aufstellung)
        if (a.startet)
            l.push_back(aktivenschluessel(a));
    return l;
}

bool teamaenderungWirkt(const Veranstaltung &v, const Starter &von, const Teamaenderung &a)
{
    const Starter *s = findeStarter(v, von.id);
    if (!s)
        return false;
    const auto text = [](const Starter &x, const std::string &schluessel) {
        const auto i = std::find_if(x.aufstellung.begin(), x.aufstellung.end(), [&](const Aktiver &y) { return aktivenschluessel(y) == schluessel; });
        return i == x.aufstellung.end() ? std::string() : aktiverText(*i);
    };
    for (const Aktivenwechsel &w : a.aktive) {
        const auto wiederDa = [&](const std::string &f) { return std::any_of(a.aktive.begin(), a.aktive.end(), [&](const Aktivenwechsel &x) { return x.jetzt == f; }); };
        if (std::any_of(w.frueher.begin(), w.frueher.end(), [&](const std::string &f) { return !wiederDa(f) && !text(*s, f).empty(); }))
            return false;
        if (!w.jetzt.empty() && (text(*s, w.jetzt).empty() || text(*s, w.jetzt) != text(von, w.jetzt)))
            return false;
    }
    const std::vector<std::string> hier = aufgestellte(*s), soll = aufgestellte(von);
    return !a.startende || (hier.size() == soll.size() && std::is_permutation(hier.begin(), hier.end(), soll.begin()));
}

const Staatsangehoerigkeitsregel *staatsangehoerigkeitsregel(const Turnier &t, const Regelwerk &regeln)
{
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    if (!a || (a->teilnehmer.staatsangehoerigkeit.mindestanteilProzent <= 0 && a->teilnehmer.staatsangehoerigkeit.mindestanzahl <= 0))
        return nullptr;
    const Staatsangehoerigkeitsregel &r = a->teilnehmer.staatsangehoerigkeit;
    const auto hat = [](const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); };
    const bool immer = r.startklassen.empty() && r.turnierformen.empty();
    return immer || hat(r.startklassen, t.startklasse) || hat(r.turnierformen, t.turnierform) ? &r : nullptr;
}

namespace {

struct Zusammensetzung {
    int herren = 0, damen = 0, unbekannt = 0;
    int ausland = 0, inland = 0, ohneNation = 0;
    int alle() const { return herren + damen + unbekannt; }
};

// `nation`: verlangte Nationalität, leer = keine
Zusammensetzung zaehle(const Starter &s, const std::vector<std::string> &aktive, const std::string &nation)
{
    Zusammensetzung z;
    for (const Aktiver &a : s.aufstellung) {
        if (std::find(aktive.begin(), aktive.end(), aktivenschluessel(a)) == aktive.end())
            continue;
        ++(a.geschlecht == "m" ? z.herren : a.geschlecht == "w" ? z.damen : z.unbekannt);
        z.ausland += !a.nationalitaet.empty() && a.nationalitaet != "GER";
        z.inland += !nation.empty() && a.nationalitaet == nation;
        z.ohneNation += a.nationalitaet.empty();
    }
    return z;
}

// Grenzen laut Startliste
void pruefeTeamgrenzen(std::vector<std::string> &r, const Turnier &t, const Starter &s, const Zusammensetzung &z)
{
    const auto grenzen = [&](int n, const std::string &wer) {
        if (s.aufstellungMin >= 0 && n < s.aufstellungMin)
            r.push_back(satz("%1: %2 aufgestellt, mindestens %3 verlangt", wer, n, s.aufstellungMin));
        if (s.aufstellungMax >= 0 && n > s.aufstellungMax)
            r.push_back(satz("%1: %2 aufgestellt, höchstens %3 erlaubt", wer, n, s.aufstellungMax));
    };
    if (t.wettbewerbsart == "Formation") {
        grenzen(z.herren, SATZTEXT("Herren"));
        grenzen(z.damen, SATZTEXT("Damen"));
        if (z.unbekannt > 0 && (s.aufstellungMin >= 0 || s.aufstellungMax >= 0))
            r.push_back(satz("bei %1 Aktiven fehlt das Geschlecht", z.unbekannt));
    } else {
        grenzen(z.alle(), SATZTEXT("Aktive"));
    }
}

// Grenzen der Wettbewerbsart, wenn die Startliste keine nennt
void pruefeArtgrenzen(std::vector<std::string> &r, const Artablauf &a, int n)
{
    const bool paare = a.teilnehmer.einheit == "paar";
    const int je = paare ? 2 : 1;
    if (a.teilnehmer.startendMin > 0 && n < a.teilnehmer.startendMin * je)
        r.push_back(satz("%1: %2 aufgestellt, mindestens %3 verlangt", SATZTEXT("Aktive"), n, a.teilnehmer.startendMin * je));
    if (a.teilnehmer.startendMax > 0 && n > a.teilnehmer.startendMax * je)
        r.push_back(satz("%1: %2 aufgestellt, höchstens %3 erlaubt", SATZTEXT("Aktive"), n, a.teilnehmer.startendMax * je));
    if (paare && n % 2)
        r.push_back(satz("%1 Aktive ergeben keine ganzen Paare", n));
}

// Gemeldet wird nur die Zahl der Damen und Herren, nicht wer mit wem tanzt: Mindestens die halbe
// Differenz sind gleichgeschlechtliche Paare (G I 2.1).
void pruefeGleichgeschlechtliche(std::vector<std::string> &r, const Paarzusammensetzung &g, const std::string &startklasse, const Zusammensetzung &z)
{
    const int paare = (z.herren + z.damen) / 2, gleich = std::abs(z.herren - z.damen) / 2;
    if (g.hoechstanteilProzent >= 0 && std::find(g.startklassen.begin(), g.startklassen.end(), startklasse) != g.startklassen.end()
        && 100 * gleich > g.hoechstanteilProzent * paare)
        r.push_back(satz("%1 Damen und %2 Herren: Mindestens %3 von %4 Paaren sind gleichgeschlechtlich, höchstens %5 % erlaubt (%6)", z.damen,
                         z.herren, gleich, paare, g.hoechstanteilProzent, g.fundstelle));
}

void pruefeNationalitaet(std::vector<std::string> &r, const Staatsangehoerigkeitsregel &anteil, const std::string &nation, const Zusammensetzung &z)
{
    if (nation.empty())
        r.push_back(satz("Land des Teams fehlt, die Nationalität der Startenden ist nicht prüfbar (%1)", anteil.fundstelle));
    const int n = z.alle();
    if (nation.empty() || n == 0)
        return;
    const int noetig = (n * anteil.mindestanteilProzent + 99) / 100; // aufgerundet: 50 % von 13 sind 7
    if (z.inland < noetig)
        r.push_back(satz("%1 von %2 Startenden mit Nationalität %3, mindestens %4 verlangt (%5 %, %6)", z.inland, n, nation, noetig,
                         anteil.mindestanteilProzent, anteil.fundstelle));
    if (z.inland < anteil.mindestanzahl)
        r.push_back(satz("%1 von %2 Startenden mit Nationalität %3, mindestens %4 verlangt (%5)", z.inland, n, nation, anteil.mindestanzahl, anteil.fundstelle));
    if (z.ohneNation > 0)
        r.push_back(satz("bei %1 Startenden fehlt die Nationalität, sie zählen nicht als %2 (%3)", z.ohneNation, nation, anteil.fundstelle));
}

} // namespace

std::vector<std::string> pruefeAufstellung(const Turnier &t, const Regelwerk &regeln, const Starter &s, const std::vector<std::string> &aktive)
{
    std::vector<std::string> r;
    // Die Namen der Tanzenden sind Pflicht (TSO G I 11.5, 11.11, G II 61.5, 61.11, I 13.3.2, 13.4).
    if (s.aufstellung.empty())
        return {satz("keine Aktiven erfasst")};
    if (aktive.empty())
        return {satz("niemand aufgestellt")};
    const Staatsangehoerigkeitsregel *anteil = staatsangehoerigkeitsregel(t, regeln);
    const std::string nation = !anteil ? std::string() : anteil->nation.empty() ? s.verein.nation : anteil->nation;
    const Zusammensetzung z = zaehle(s, aktive, nation);
    pruefeTeamgrenzen(r, t, s, z);
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    if (a && s.aufstellungMin < 0 && s.aufstellungMax < 0)
        pruefeArtgrenzen(r, *a, z.alle());
    if (a && z.unbekannt == 0 && z.herren + z.damen > 0)
        pruefeGleichgeschlechtliche(r, a->teilnehmer.gleichgeschlechtlich, t.startklasse, z);
    if (s.aufstellungAusland >= 0 && z.ausland > s.aufstellungAusland)
        r.push_back(satz("%1 ausländische Aktive aufgestellt, höchstens %2 erlaubt", z.ausland, s.aufstellungAusland));
    if (anteil)
        pruefeNationalitaet(r, *anteil, nation, z);
    return r;
}

bool gleichePerson(const Person &a, const Person &b)
{
    if (!a.dtvId.empty() && !b.dtvId.empty())
        return a.dtvId == b.dtvId;
    if (!a.wdsfId.empty() && !b.wdsfId.empty())
        return a.wdsfId == b.wdsfId;
    return din5007(a.nachname) == din5007(b.nachname) && din5007(a.vorname) == din5007(b.vorname);
}

namespace {

// Startende, die nicht als Ersatz gemeldet sind
std::string nichtGemeldeterErsatz(const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde)
{
    const auto erlaubt = einsetzbare(t, regeln, s, startnummer, runde), tanzen = startende(t, runde, s);
    std::string fremd;
    for (const Aktiver *x : sortierteAktive(s))
        if (const std::string id = aktivenschluessel(*x); std::find(tanzen.begin(), tanzen.end(), id) != tanzen.end()
                                                          && std::find(erlaubt.begin(), erlaubt.end(), id) == erlaubt.end())
            fremd += (fremd.empty() ? "" : ", ") + x->person.vorname + " " + x->person.nachname;
    return fremd;
}

void pruefeErsatz(std::vector<std::string> &r, const Turnier &t, const Regelwerk &regeln, const Artablauf *a, const Starter &s, int startnummer, int runde)
{
    if (stammrunde(t, s, startnummer, runde) != runde) {
        if (const std::string fremd = nichtGemeldeterErsatz(t, regeln, s, startnummer, runde); !fremd.empty())
            r.push_back(satz("nicht als Ersatz gemeldet: %1", fremd));
    } else if (const int n = static_cast<int>(ersatzleute(t, s.id).size()); a && n > a->teilnehmer.ersatzMax) {
        r.push_back(satz("%1 Ersatzleute gemeldet, höchstens %2 erlaubt", n, a->teilnehmer.ersatzMax));
    }
}

// Wer im Team bis zu dieser Runde getanzt hat; vor der ersten Runde die Vormerkung.
std::set<std::string> tanzendeBis(const Turnier &t, const Starter &team, int startnummer, int runde)
{
    std::set<std::string> dort;
    const auto nimm = [&](int i) {
        const std::vector<std::string> l = startende(t, i, team);
        dort.insert(l.begin(), l.end());
    };
    if (t.runden.empty())
        nimm(0);
    for (int i : getanzteRunden(t, startnummer))
        if (i <= runde)
            nimm(i);
    return dort;
}

void pruefeNurEinTeam(std::vector<std::string> &r, const Turnier &t, const Starter &s, const std::vector<std::string> &dabei, const Starter &anderes,
                      int startnummer, int runde, const std::string &fundstelle)
{
    const std::set<std::string> dort = tanzendeBis(t, anderes, startnummer, runde);
    for (const Aktiver &x : s.aufstellung)
        if (std::find(dabei.begin(), dabei.end(), aktivenschluessel(x)) != dabei.end()
            && std::any_of(anderes.aufstellung.begin(), anderes.aufstellung.end(), [&](const Aktiver &y) {
                   return dort.count(aktivenschluessel(y)) && gleichePerson(x.person, y.person);
               }))
            r.push_back(satz("%1 %2 tanzt auch in Nr. %3 %4, erlaubt ist nur ein Team (%5)", x.person.vorname, x.person.nachname, startnummer,
                             anzeigename(anderes), fundstelle));
}

} // namespace

std::vector<std::string> aufstellungsbefund(const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde)
{
    if (unveraendert(t, s, startnummer, runde))
        return {};
    std::vector<std::string> r = pruefeAufstellung(t, regeln, s, startende(t, runde, s));
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    if (const int n = ersatzeinsaetze(t, s, startnummer, runde); a && a->teilnehmer.ersatzMax > 0 && n > a->teilnehmer.ersatzMax)
        r.push_back(satz("%1 Ersatzleute im Turnier eingesetzt, höchstens %2 erlaubt", n, a->teilnehmer.ersatzMax));
    if (hatErsatz(t, regeln))
        pruefeErsatz(r, t, regeln, a, s, startnummer, runde);
    if (!a || a->teilnehmer.nurEinTeam.empty())
        return r;
    const auto dabei = startende(t, runde, s);
    for (const Meldung &m : t.meldungen) {
        const Starter *anderes = m.startnummer != startnummer && m.starterId != s.id ? findeStarter(v, m.starterId) : nullptr;
        if (anderes && m.status != Meldestatus::Abgemeldet)
            pruefeNurEinTeam(r, t, s, dabei, *anderes, m.startnummer, runde, a->teilnehmer.nurEinTeam);
    }
    return r;
}

std::vector<std::string> aufstellungshinweise(const Veranstaltung &v, const Turnier &t, int runde)
{
    std::vector<std::string> r;
    if (!hatAufstellung(t))
        return r;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    std::vector<const Meldung *> ms;
    for (const Meldung &m : t.meldungen) {
        const bool tanzt = runde < static_cast<int>(t.runden.size())
                               ? std::count(t.runden[static_cast<std::size_t>(runde)].startnummern.begin(),
                                            t.runden[static_cast<std::size_t>(runde)].startnummern.end(), m.startnummer) > 0
                               : m.status != Meldestatus::Abgemeldet && m.anwesenheit != Anwesenheit::FehltEntschuldigt
                                     && m.anwesenheit != Anwesenheit::FehltUnentschuldigt;
        if (tanzt)
            ms.push_back(&m);
    }
    std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    for (const Meldung *m : ms) {
        const Starter *s = findeStarter(v, m->starterId);
        if (!s)
            continue;
        std::string text;
        for (const std::string &x : aufstellungsbefund(v, t, regeln, *s, m->startnummer, runde))
            text += (text.empty() ? "" : "; ") + x;
        if (const std::string x = kDigitaleAufstellungErprobung ? std::string() : digitalerBefund(v, t, s->id, runde); !x.empty())
            text += (text.empty() ? "" : "; ") + x;
        if (!text.empty())
            r.push_back(satz("Nr. %1 %2: %3", m->startnummer, anzeigename(*s), text));
    }
    return r;
}

// --- Digitale Startaufstellung ---

namespace {
const DigitaleAufstellung *fuerTeam(const std::vector<DigitaleAufstellung> &l, int starterId)
{
    const auto da = std::find_if(l.begin(), l.end(), [&](const DigitaleAufstellung &a) { return a.starterId == starterId; });
    return da == l.end() ? nullptr : &*da;
}
void ersetze(std::vector<DigitaleAufstellung> &l, const DigitaleAufstellung &a)
{
    std::erase_if(l, [&](const DigitaleAufstellung &x) { return x.starterId == a.starterId; });
    l.push_back(a);
}
int nummer(const std::string &s)
{
    int n = 0;
    const auto [ende, fehler] = std::from_chars(s.data(), s.data() + s.size(), n);
    return fehler == std::errc() && ende == s.data() + s.size() && n > 0 ? n : 0;
}
std::string kuerzelstamm(const Turnier &t, int runde)
{
    const std::string p = phaseDerRunde(t, runde);
    // Die erste Auswahlrunde ist die Vorrunde, auch als Phase „vorrunde-klein“ (kleines Feld).
    const bool ersteAuswahl = runde == 0 && istAuswahlrunde(t.runden.front());
    return p == "vorrunde" || ersteAuswahl ? "VR"
           : p == "zwischenrunde"  ? "ZR"
           : p == "hoffnungsrunde" ? "HR"
           : p == "kleines-finale" ? "KF"
           : istPlatzierungsrunde(t.runden[static_cast<std::size_t>(runde)]) ? "ER" : "ZR";
}
} // namespace

std::string aufstellungskuerzel(const Turnier &t, int runde)
{
    if (runde < 0 || runde >= static_cast<int>(t.runden.size()))
        return {};
    const std::string stamm = kuerzelstamm(t, runde);
    int n = 1;
    for (int i = 0; i < runde; ++i)
        n += kuerzelstamm(t, i) == stamm;
    return stamm == "ZR" || n > 1 ? stamm + std::to_string(n) : stamm;
}

Aufstellungsanfrage aufstellungsanfrage(const Veranstaltung &v, const Turnier &t, int starterId, bool auchOhneKennzeichen)
{
    const Starter *s = findeStarter(v, starterId);
    const auto m = std::find_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &x) { return x.starterId == starterId; });
    if (!s || m == t.meldungen.end())
        return {};
    const int ursprung = ursprungDerMeldung(t, *m);
    for (const Turnier &x : v.turniere)
        if (x.id == ursprung && (x.digitaleAufstellung || (auchOhneKennzeichen && x.ausEsv && s->ausEsv)))
            if (const int turnier = nummer(x.turnierNummer), team = nummer(s->paarId); turnier && team)
                return {turnier, team, std::max(0, vorliegendeStartkarte(t, *s))};
    return {};
}

bool hatDigitaleAufstellung(const Veranstaltung &v, const Turnier &t, bool auchOhneKennzeichen)
{
    return hatAufstellung(t)
           && std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
                  return aufstellungsanfrage(v, t, m.starterId, auchOhneKennzeichen).turnier > 0;
              });
}

const DigitaleAufstellung *rundenabruf(const Turnier &t, int runde, int starterId)
{
    return runde < 0 || runde >= static_cast<int>(t.runden.size()) ? nullptr
                                                                   : fuerTeam(t.runden[static_cast<std::size_t>(runde)].digitaleAufstellungen, starterId);
}

const DigitaleAufstellung *letzteAufstellung(const Turnier &t, int starterId) { return fuerTeam(t.letzteAufstellungen, starterId); }

void merkeAbruf(Turnier &t, int runde, const DigitaleAufstellung &a)
{
    if (a.stand != Abrufstand::Vorschau && runde >= 0 && runde < static_cast<int>(t.runden.size()))
        ersetze(t.runden[static_cast<std::size_t>(runde)].digitaleAufstellungen, a);
    if (a.version > 0 && a.stand != Abrufstand::Veraltet) // „Veraltet“ wiederholt nur den letzten Stand
        ersetze(t.letzteAufstellungen, a);
}

std::vector<std::string> aktiveImEinsatz(const Starter &s, const DigitaleAufstellung &a, std::string *grund)
{
    std::vector<std::string> r;
    std::string fremd;
    for (const std::string &id : a.einsatz) {
        const auto da = std::find_if(s.aufstellung.begin(), s.aufstellung.end(), [&](const Aktiver &x) { return x.person.dtvId == id; });
        if (da != s.aufstellung.end())
            r.push_back(aktivenschluessel(*da));
        else
            fremd += (fremd.empty() ? "" : ", ") + id;
    }
    if (grund)
        *grund = !fremd.empty() ? satz("nicht in der geladenen Startliste: %1", fremd) : r.empty() ? satz("die ESV nennt niemanden im Einsatz") : std::string();
    return fremd.empty() ? r : std::vector<std::string>();
}

std::vector<std::string> aktiveAlsErsatz(const Starter &s, const DigitaleAufstellung &a)
{
    std::vector<std::string> r;
    for (const Aktiver &x : s.aufstellung)
        if (!x.person.dtvId.empty() && std::find(a.ersatz.begin(), a.ersatz.end(), x.person.dtvId) != a.ersatz.end())
            r.push_back(aktivenschluessel(x));
    return r;
}

bool letzterStandGilt(const Turnier &t, int runde, const Starter &s)
{
    const DigitaleAufstellung *l = letzteAufstellung(t, s.id);
    if (!l || aktiveImEinsatz(s, *l).empty())
        return false;
    int uebernommen = 0;
    for (int i = 0; i <= runde; ++i)
        if (const DigitaleAufstellung *a = rundenabruf(t, i, s.id); a && (a->stand == Abrufstand::Uebernommen || a->stand == Abrufstand::Veraltet))
            uebernommen = std::max(uebernommen, a->version);
    return startende(t, runde, s).empty() || l->version > uebernommen;
}

bool entsprichtAbruf(const Turnier &t, int runde, const Starter &s)
{
    const DigitaleAufstellung *a = rundenabruf(t, runde, s.id);
    if (!a)
        return false;
    auto dort = aktiveImEinsatz(s, *a), hier = startende(t, runde, s);
    std::sort(dort.begin(), dort.end());
    std::sort(hier.begin(), hier.end());
    return !dort.empty() && dort == hier;
}

int vorliegendeStartkarte(const Turnier &t, const Starter &s)
{
    const auto da = std::find_if(t.startkarten.begin(), t.startkarten.end(), [&](const Turnier::Startkarte &x) { return x.starterId == s.id; });
    return da == t.startkarten.end() ? s.startkarte : std::max(da->version, s.startkarte);
}

void bestaetigeStartkarte(Turnier &t, const Starter &s)
{
    std::erase_if(t.startkarten, [&](const Turnier::Startkarte &x) { return x.starterId == s.id; });
    t.startkarten.push_back({s.id, s.startkarteEsv});
}

std::string digitalerBefund(const Veranstaltung &v, const Turnier &t, int starterId, int runde)
{
    const Starter *s = findeStarter(v, starterId);
    if (!s || runde < 0 || runde >= static_cast<int>(t.runden.size()) || aufstellungsanfrage(v, t, starterId).turnier == 0)
        return {};
    const auto &l = t.runden[static_cast<std::size_t>(runde)].aufstellungen;
    const bool eigene = std::any_of(l.begin(), l.end(), [&](const Rundenaufstellung &a) { return a.starterId == starterId; });
    const DigitaleAufstellung *a = rundenabruf(t, runde, starterId);
    if (a && a->stand == Abrufstand::Veraltet) {
        return !eigene || entsprichtAbruf(t, runde, *s) ? satz("Aufstellung nicht aktuell, die ESV war nicht erreichbar") : std::string();
    }
    if (eigene || (a && a->stand != Abrufstand::Konflikt))
        return {};
    return a ? satz("Aufstellung der ESV passt nicht zur Startkarte, bitte mit dem Team klären")
             : satz("Aufstellung für diese Runde nicht aus der ESV übernommen");
}

std::vector<int> getanzteRunden(const Turnier &t, int startnummer)
{
    std::vector<int> l;
    for (std::size_t i = 0; i < t.runden.size(); ++i) {
        const Runde &r = t.runden[i];
        const bool fehlt = std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) {
            return a.startnummer == startnummer && a.art == Ausfallart::NichtAngetreten && a.abTanz <= 0;
        });
        if (!fehlt && std::count(r.startnummern.begin(), r.startnummern.end(), startnummer))
            l.push_back(static_cast<int>(i));
    }
    return l;
}

bool hatErsatz(const Turnier &t, const Regelwerk &regeln)
{
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    return a ? a->teilnehmer.ersatzMax > 0 : t.wettbewerbsart.find("Formation") != std::string::npos;
}

int stammrunde(const Turnier &t, const Starter &s, int startnummer, int runde)
{
    for (int i : getanzteRunden(t, startnummer))
        if (i < runde && !startende(t, i, s).empty())
            return i;
    return runde;
}

bool unveraendert(const Turnier &t, const Starter &s, int startnummer, int runde)
{
    int davor = -1;
    for (int i : getanzteRunden(t, startnummer))
        if (i < runde)
            davor = i;
    if (davor < 0)
        return false;
    auto vorher = startende(t, davor, s), jetzt = startende(t, runde, s);
    std::sort(vorher.begin(), vorher.end());
    std::sort(jetzt.begin(), jetzt.end());
    return !jetzt.empty() && vorher == jetzt;
}

std::vector<std::string> ersatzleute(const Turnier &t, int starterId)
{
    for (const Rundenaufstellung &a : t.ersatzleute)
        if (a.starterId == starterId)
            return a.aktive;
    return {};
}

void meldeErsatz(Turnier &t, const Starter &s, const std::vector<std::string> &aktive)
{
    std::vector<std::string> l;
    for (const Aktiver &a : s.aufstellung)
        if (const std::string id = aktivenschluessel(a); std::find(aktive.begin(), aktive.end(), id) != aktive.end())
            l.push_back(id);
    std::erase_if(t.ersatzleute, [&](const Rundenaufstellung &a) { return a.starterId == s.id; });
    if (!l.empty())
        t.ersatzleute.push_back({s.id, l});
}

std::vector<std::string> einsetzbare(const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde)
{
    const int stamm = stammrunde(t, s, startnummer, runde);
    std::vector<std::string> r;
    if (stamm == runde || !hatErsatz(t, regeln)) {
        for (const Aktiver &a : s.aufstellung)
            r.push_back(aktivenschluessel(a));
        return r;
    }
    r = startende(t, stamm, s);
    for (const std::string &a : ersatzleute(t, s.id))
        if (std::find(r.begin(), r.end(), a) == r.end())
            r.push_back(a);
    return r;
}

int ersatzeinsaetze(const Turnier &t, const Starter &s, int startnummer, int runde)
{
    std::vector<std::string> erste;
    std::set<std::string> ersatz;
    bool begonnen = false;
    for (int i : getanzteRunden(t, startnummer)) {
        if (i > runde)
            break;
        const auto l = startende(t, i, s);
        if (l.empty())
            continue; // nicht erfasst, wird gesondert gemeldet
        if (!begonnen)
            erste = l;
        begonnen = true;
        for (const std::string &a : l)
            if (std::find(erste.begin(), erste.end(), a) == erste.end())
                ersatz.insert(a);
    }
    return static_cast<int>(ersatz.size());
}

std::vector<Einsatz> einsaetze(const Turnier &t, const Starter &s, int startnummer)
{
    std::vector<Einsatz> r;
    for (const Aktiver *a : sortierteAktive(s))
        r.push_back({a, {}});
    for (int i : getanzteRunden(t, startnummer)) {
        const auto l = startende(t, i, s);
        for (Einsatz &e : r)
            if (std::find(l.begin(), l.end(), aktivenschluessel(*e.aktiver)) != l.end())
                e.runden.push_back(i);
    }
    std::erase_if(r, [](const Einsatz &e) { return e.runden.empty(); });
    return r;
}

std::vector<const Aktiver *> eingesetzteAktive(const Turnier &t, const Starter &s, int startnummer)
{
    std::vector<const Aktiver *> r;
    for (const Einsatz &e : einsaetze(t, s, startnummer))
        r.push_back(e.aktiver);
    return r;
}

} // namespace tz

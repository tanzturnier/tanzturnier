#include "kern/aufstellung.h"

#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <set>

namespace tz {

bool hatAufstellung(const Turnier &t)
{
    return t.wettbewerbsart == "Formation" || t.wettbewerbsart == "Solo-Formation" || t.wettbewerbsart == "FormationJMC" || t.wettbewerbsart == "SmallGroup"
           || t.wettbewerbsart.ends_with(" Team"); // WDSF Synchro und Choreographic
}

std::string aktivenschluessel(const Aktiver &a)
{
    return a.person.dtvId.empty() ? a.person.nachname + ", " + a.person.vorname : a.person.dtvId;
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

const Staatsangehoerigkeitsregel *staatsangehoerigkeitsregel(const Turnier &t, const Regelwerk &regeln)
{
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    if (!a || a->teilnehmer.staatsangehoerigkeit.mindestanteilProzent <= 0)
        return nullptr;
    const Staatsangehoerigkeitsregel &r = a->teilnehmer.staatsangehoerigkeit;
    const auto hat = [](const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); };
    return hat(r.startklassen, t.startklasse) || hat(r.turnierformen, t.turnierform) ? &r : nullptr;
}

std::vector<std::string> pruefeAufstellung(const Turnier &t, const Regelwerk &regeln, const Starter &s, const std::vector<std::string> &aktive)
{
    std::vector<std::string> r;
    const Staatsangehoerigkeitsregel *anteil = staatsangehoerigkeitsregel(t, regeln);
    int herren = 0, damen = 0, unbekannt = 0, ausland = 0, inland = 0, ohneNation = 0;
    for (const Aktiver &a : s.aufstellung) {
        if (std::find(aktive.begin(), aktive.end(), aktivenschluessel(a)) == aktive.end())
            continue;
        ++(a.geschlecht == "m" ? herren : a.geschlecht == "w" ? damen : unbekannt);
        ausland += !a.nationalitaet.empty() && a.nationalitaet != "GER";
        inland += anteil && a.nationalitaet == anteil->nation;
        ohneNation += a.nationalitaet.empty();
    }
    const auto grenzen = [&](int n, const std::string &wer) {
        if (s.aufstellungMin >= 0 && n < s.aufstellungMin)
            r.push_back(satz("%1: %2 aufgestellt, mindestens %3 verlangt", wer, n, s.aufstellungMin));
        if (s.aufstellungMax >= 0 && n > s.aufstellungMax)
            r.push_back(satz("%1: %2 aufgestellt, höchstens %3 erlaubt", wer, n, s.aufstellungMax));
    };
    if (t.wettbewerbsart == "Formation") {
        grenzen(herren, SATZTEXT("Herren"));
        grenzen(damen, SATZTEXT("Damen"));
        if (unbekannt > 0 && (s.aufstellungMin >= 0 || s.aufstellungMax >= 0))
            r.push_back(satz("bei %1 Aktiven fehlt das Geschlecht", unbekannt));
    } else {
        grenzen(herren + damen + unbekannt, SATZTEXT("Aktive"));
    }
    if (s.aufstellungAusland >= 0 && ausland > s.aufstellungAusland)
        r.push_back(satz("%1 ausländische Aktive aufgestellt, höchstens %2 erlaubt", ausland, s.aufstellungAusland));
    if (const int n = herren + damen + unbekannt; anteil && n > 0) {
        const int noetig = (n * anteil->mindestanteilProzent + 99) / 100; // aufgerundet: 50 % von 13 sind 7
        if (inland < noetig)
            r.push_back(satz("%1 von %2 Startenden mit Nationalität %3, mindestens %4 verlangt (%5 %, %6)", inland, n, anteil->nation, noetig,
                             anteil->mindestanteilProzent, anteil->fundstelle));
        if (ohneNation > 0)
            r.push_back(satz("bei %1 Startenden fehlt die Nationalität, sie zählen nicht als %2 (%3)", ohneNation, anteil->nation, anteil->fundstelle));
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
        for (const std::string &x : pruefeAufstellung(t, regeln, *s, startende(t, runde, *s)))
            text += (text.empty() ? "" : "; ") + x;
        if (!text.empty())
            r.push_back(satz("Nr. %1 %2: %3", m->startnummer, anzeigename(*s), text));
    }
    return r;
}

std::vector<const Aktiver *> eingesetzteAktive(const Turnier &t, const Starter &s, int startnummer)
{
    std::set<std::string> dabei;
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        if (std::count(t.runden[i].startnummern.begin(), t.runden[i].startnummern.end(), startnummer))
            for (const std::string &a : startende(t, static_cast<int>(i), s))
                dabei.insert(a);
    std::vector<const Aktiver *> r = sortierteAktive(s);
    std::erase_if(r, [&](const Aktiver *a) { return !dabei.count(aktivenschluessel(*a)); });
    return r;
}

} // namespace tz

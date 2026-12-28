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

Aktivenfehler aendereAktive(Veranstaltung &v, const Aktivenaenderung &a)
{
    Starter *s = findeStarter(v, a.starterId);
    if (!s || !aktiveBearbeitbar(*s))
        return Aktivenfehler::NichtBearbeitbar;
    const auto stelle = [&](const std::string &schluessel) {
        return std::find_if(s->aufstellung.begin(), s->aufstellung.end(), [&](const Aktiver &x) { return aktivenschluessel(x) == schluessel; });
    };
    const auto alt = a.alt.empty() ? s->aufstellung.end() : stelle(a.alt);
    if (!a.alt.empty() && alt == s->aufstellung.end())
        return Aktivenfehler::Unbekannt;
    if (!a.neu) {
        if (a.alt.empty())
            return Aktivenfehler::Unbekannt;
        for (const Turnier &t : v.turniere)
            if (std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return m.starterId == s->id; }))
                for (std::size_t i = 0; i < t.runden.size(); ++i)
                    if (const auto l = startende(t, static_cast<int>(i), *s); std::find(l.begin(), l.end(), a.alt) != l.end())
                        return Aktivenfehler::HatGetanzt;
        s->aufstellung.erase(alt);
        return Aktivenfehler::Keiner;
    }
    Aktiver neu = *a.neu;
    neu.vonHand = true;
    if (neu.person.nachname.empty() || neu.person.vorname.empty())
        return Aktivenfehler::NameFehlt;
    const std::string schluessel = aktivenschluessel(neu);
    if (const auto da = stelle(schluessel); da != s->aufstellung.end() && da != alt)
        return Aktivenfehler::Doppelt;
    if (a.alt.empty()) {
        neu.startet = false; // aufgestellt wird je Runde
        s->aufstellung.push_back(neu);
        return Aktivenfehler::Keiner;
    }
    neu.startet = alt->startet;
    *alt = neu;
    for (Turnier &t : v.turniere)
        for (Runde &r : t.runden)
            for (Rundenaufstellung &x : r.aufstellungen)
                if (x.starterId == s->id)
                    std::replace(x.aktive.begin(), x.aktive.end(), a.alt, schluessel);
    return Aktivenfehler::Keiner;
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
    int herren = 0, damen = 0, unbekannt = 0, ausland = 0, inland = 0, ohneNation = 0;
    for (const Aktiver &a : s.aufstellung) {
        if (std::find(aktive.begin(), aktive.end(), aktivenschluessel(a)) == aktive.end())
            continue;
        ++(a.geschlecht == "m" ? herren : a.geschlecht == "w" ? damen : unbekannt);
        ausland += !a.nationalitaet.empty() && a.nationalitaet != "GER";
        inland += !nation.empty() && a.nationalitaet == nation;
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
    if (const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart); a && s.aufstellungMin < 0 && s.aufstellungMax < 0) {
        const bool paare = a->teilnehmer.einheit == "paar";
        const int n = herren + damen + unbekannt, je = paare ? 2 : 1;
        if (a->teilnehmer.startendMin > 0 && n < a->teilnehmer.startendMin * je)
            r.push_back(satz("%1: %2 aufgestellt, mindestens %3 verlangt", SATZTEXT("Aktive"), n, a->teilnehmer.startendMin * je));
        if (a->teilnehmer.startendMax > 0 && n > a->teilnehmer.startendMax * je)
            r.push_back(satz("%1: %2 aufgestellt, höchstens %3 erlaubt", SATZTEXT("Aktive"), n, a->teilnehmer.startendMax * je));
        if (paare && n % 2)
            r.push_back(satz("%1 Aktive ergeben keine ganzen Paare", n));
    }
    if (s.aufstellungAusland >= 0 && ausland > s.aufstellungAusland)
        r.push_back(satz("%1 ausländische Aktive aufgestellt, höchstens %2 erlaubt", ausland, s.aufstellungAusland));
    if (anteil && nation.empty())
        r.push_back(satz("Land des Teams fehlt, die Nationalität der Startenden ist nicht prüfbar (%1)", anteil->fundstelle));
    if (const int n = herren + damen + unbekannt; anteil && !nation.empty() && n > 0) {
        const int noetig = (n * anteil->mindestanteilProzent + 99) / 100; // aufgerundet: 50 % von 13 sind 7
        if (inland < noetig)
            r.push_back(satz("%1 von %2 Startenden mit Nationalität %3, mindestens %4 verlangt (%5 %, %6)", inland, n, nation, noetig,
                             anteil->mindestanteilProzent, anteil->fundstelle));
        if (inland < anteil->mindestanzahl)
            r.push_back(satz("%1 von %2 Startenden mit Nationalität %3, mindestens %4 verlangt (%5)", inland, n, nation, anteil->mindestanzahl, anteil->fundstelle));
        if (ohneNation > 0)
            r.push_back(satz("bei %1 Startenden fehlt die Nationalität, sie zählen nicht als %2 (%3)", ohneNation, nation, anteil->fundstelle));
    }
    return r;
}

// Dieselbe Person? Gleiche Nummer; der Name zählt nur, wenn keine Nummer zum Vergleich da ist.
static bool gleichePerson(const Person &a, const Person &b)
{
    if (!a.dtvId.empty() && !b.dtvId.empty())
        return a.dtvId == b.dtvId;
    if (!a.wdsfId.empty() && !b.wdsfId.empty())
        return a.wdsfId == b.wdsfId;
    return din5007(a.nachname) == din5007(b.nachname) && din5007(a.vorname) == din5007(b.vorname);
}

std::vector<std::string> aufstellungsbefund(const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln, const Starter &s, int startnummer, int runde)
{
    std::vector<std::string> r = pruefeAufstellung(t, regeln, s, startende(t, runde, s));
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    if (const int n = ersatzeinsaetze(t, s, startnummer, runde); a && a->teilnehmer.ersatzMax > 0 && n > a->teilnehmer.ersatzMax)
        r.push_back(satz("%1 Ersatzleute im Turnier eingesetzt, höchstens %2 erlaubt", n, a->teilnehmer.ersatzMax));
    if (!a || a->teilnehmer.nurEinTeam.empty())
        return r;
    const auto dabei = startende(t, runde, s);
    for (const Meldung &m : t.meldungen) {
        const Starter *anderes = m.startnummer != startnummer && m.starterId != s.id ? findeStarter(v, m.starterId) : nullptr;
        if (!anderes || m.status == Meldestatus::Abgemeldet)
            continue;
        // Wer dort bis zu dieser Runde getanzt hat; vor der ersten Runde die Vormerkung.
        std::set<std::string> dort;
        if (t.runden.empty())
            for (const std::string &x : startende(t, 0, *anderes))
                dort.insert(x);
        for (int i : getanzteRunden(t, m.startnummer))
            if (i <= runde)
                for (const std::string &x : startende(t, i, *anderes))
                    dort.insert(x);
        for (const Aktiver &x : s.aufstellung)
            if (std::find(dabei.begin(), dabei.end(), aktivenschluessel(x)) != dabei.end()
                && std::any_of(anderes->aufstellung.begin(), anderes->aufstellung.end(), [&](const Aktiver &y) {
                       return dort.count(aktivenschluessel(y)) && gleichePerson(x.person, y.person);
                   }))
                r.push_back(satz("%1 %2 tanzt auch in Nr. %3 %4, erlaubt ist nur ein Team (%5)", x.person.vorname, x.person.nachname, m.startnummer,
                                 anzeigename(*anderes), a->teilnehmer.nurEinTeam));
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
        if (!text.empty())
            r.push_back(satz("Nr. %1 %2: %3", m->startnummer, anzeigename(*s), text));
    }
    return r;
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

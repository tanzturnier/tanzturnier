#include "startnummern.h"

#include "kern/engine.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

namespace {

bool wdsfMeldung(const Veranstaltung &v, const Turnier &t, const Meldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return false;
    if (verbandDesTurniers(t) == Verband::WDSF)
        return true;
    // Kombiniertes Turnier: Die Meldung steht im führenden Turnier.
    return m.ursprungTurnierId != 0 && std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
               return x.id == m.ursprungTurnierId && verbandDesTurniers(x) == Verband::WDSF;
           });
}

} // namespace

// Vermerke mit einer Startnummer, die neu statt alt tragen sollen.
template <typename T> static void ersetzeNummer(std::vector<T> &l, int alt, int neu)
{
    for (T &x : l)
        x.startnummer = x.startnummer == alt ? neu : x.startnummer;
}

void ersetzeInRunden(Turnier &t, int alt, int neu)
{
    if (alt == neu)
        return;
    for (Runde &r : t.runden) {
        std::replace(r.startnummern.begin(), r.startnummern.end(), alt, neu);
        std::replace(r.direktWeiter.begin(), r.direktWeiter.end(), alt, neu);
        // Die gespeicherte Auslosung trägt dieselben Nummern.
        for (auto &tanz : r.auslosung.gruppen)
            for (auto &gruppe : tanz)
                std::replace(gruppe.begin(), gruppe.end(), alt, neu);
        ersetzeNummer(r.ausfaelle, alt, neu);
        ersetzeNummer(r.lifts, alt, neu);
        ersetzeNummer(r.zettelsummen, alt, neu);
        ersetzeNummer(r.schrittvermerke, alt, neu);
        ersetzeNummer(r.trickvermerke, alt, neu);
        ersetzeNummer(r.ajs.wertungen, alt, neu);
        ersetzeNummer(r.ajs.abzuege, alt, neu);
        ersetzeNummer(r.verwarnungen, alt, neu);
        ersetzeNummer(r.nachgerueckt, alt, neu);
        for (auto &x : r.nachgerueckt)
            x.fuer = x.fuer == alt ? neu : x.fuer;
    }
    for (Stichrunde &s : t.stichrunden) {
        std::replace(s.startnummern.begin(), s.startnummern.end(), alt, neu);
        ersetzeNummer(s.ausfaelle, alt, neu);
    }
}

namespace {

bool imWdsfBereich(int nummer) { return nummer >= kWdsfStartnummerVon && nummer <= kWdsfStartnummerBis; }

// Einstellige Nummern vergibt die WDSF selbst (Formationen); in einem von dort übernommenen Turnier gelten sie.
bool zulaessigIn(const Turnier &t, int nummer)
{
    return imWdsfBereich(nummer) || (!t.wdsfNummer.empty() && nummer > 0 && nummer < kWdsfStartnummerVon);
}

// Tanzt im Nummernkreis von `t` jemand dieser Art ein WDSF-Turnier?
bool kreisHatWdsf(const Veranstaltung &v, const Turnier &t, StarterArt art)
{
    for (const Turnier &x : v.turniere) {
        if (!gleicherNummernkreis(v, x, t))
            continue;
        for (const Meldung &m : x.meldungen)
            if (wdsfMeldung(v, x, m))
                if (const Starter *s = findeStarter(v, m.starterId); s && s->art == art)
                    return true;
    }
    return false;
}

void nimmAuf(Nummernbereich &b, int nummer, bool neu)
{
    ++b.anzahl;
    if (!neu)
        return;
    b.von = b.von == 0 ? nummer : std::min(b.von, nummer);
    b.bis = std::max(b.bis, nummer);
}

bool stehtFest(const Turnier &t, const Meldung &m)
{
    return m.startnummer > 0 && (!t.runden.empty() || m.anwesenheit == Anwesenheit::Anwesend);
}

std::string nameVon(const Veranstaltung &v, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    return s ? anzeigename(*s) : std::to_string(starterId);
}

// Höchstens `hoechstens` Einträge, danach „…“.
std::string aufzaehlung(const std::vector<std::string> &l, std::size_t hoechstens, const char *trenner)
{
    std::string r;
    for (std::size_t i = 0; i < l.size(); ++i) {
        if (i == hoechstens)
            return r + trenner + "…";
        r += (i ? trenner : "") + l[i];
    }
    return r;
}

// Vergebene Nummern im Nummernkreis des Starters; im Turnier selbst zählen alle.
std::set<int> vergebeneNummern(const Veranstaltung &v, const Turnier &t, StarterArt art)
{
    std::set<int> vergeben;
    const auto eigeneArt = [&](int id) {
        const Starter *s = findeStarter(v, id);
        return !s || s->art == art;
    };
    for (const Meldung &m : t.meldungen)
        vergeben.insert(m.startnummer);
    if (v.startnummernModus != StartnummernModus::JeTurnier)
        for (const Turnier &x : v.turniere)
            if (gleicherNummernkreis(v, x, t))
                for (const Meldung &m : x.meldungen)
                    if (eigeneArt(m.starterId))
                        vergeben.insert(m.startnummer);
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        for (const Starter &s : v.starter)
            if (s.art == art)
                vergeben.insert(s.globaleNummer);
    return vergeben;
}

// Hinter der höchsten Nummer des Bereichs, sonst in die erste Lücke; 0 = Bereich voll.
int freiIn(const Veranstaltung &v, const Turnier &t, int starterId, const std::set<int> &vergeben, int von, int bis)
{
    const auto nach = vergeben.upper_bound(bis);
    const int hoechste = nach == vergeben.begin() ? 0 : *std::prev(nach);
    for (int n = std::max(von, hoechste + 1); n <= bis; ++n)
        if (startnummerFrei(v, t, n, starterId))
            return n;
    for (int n = von; n <= bis; ++n)
        if (!vergeben.count(n) && startnummerFrei(v, t, n, starterId))
            return n;
    return 0;
}

int freieWdsfNummer(const Veranstaltung &v, const Turnier &t, int starterId, const std::set<int> &vergeben)
{
    // Auf Wunsch zuerst dreistellig, zweistellig erst, wenn darüber nichts mehr frei ist.
    const auto frei = [&](int bis) {
        if (v.startnummernDreistellig)
            if (const int n = freiIn(v, t, starterId, vergeben, kDreistelligVon, bis))
                return n;
        return freiIn(v, t, starterId, vergeben, kWdsfStartnummerVon, bis);
    };
    if (v.startnummernWdsfZuerst && v.startnummernModus != StartnummernModus::JeTurnier
        && v.startnummernUebrigeAb > kWdsfStartnummerVon && v.startnummernUebrigeAb <= kWdsfStartnummerBis)
        if (const int n = frei(v.startnummernUebrigeAb - 1))
            return n;
    return frei(kWdsfStartnummerBis);
}

} // namespace

std::string nummerntag(const Veranstaltung &v, const Turnier &t)
{
    return (t.datum.empty() ? v.datumVon : t.datum).substr(0, 10);
}

bool gleicherNummernkreis(const Veranstaltung &v, const Turnier &a, const Turnier &b)
{
    switch (v.startnummernModus) {
    case StartnummernModus::Einheitlich: return true;
    case StartnummernModus::JeTag: return nummerntag(v, a) == nummerntag(v, b);
    case StartnummernModus::JeTurnier: break;
    }
    return &a == &b;
}

bool tanztWdsfTurnier(const Veranstaltung &v, const Turnier &t, int starterId)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        return m && wdsfMeldung(v, x, *m);
    });
}

bool startnummerFrei(const Veranstaltung &v, const Turnier &t, int nummer, int starterId, std::optional<StarterArt> art)
{
    if (nummer <= 0)
        return false;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == nummer && m.starterId != starterId)
            return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return true;
    if (!art)
        if (const Starter *s = findeStarter(v, starterId))
            art = s->art;
    // Andere Art, anderer Nummernkreis; im Zweifel belegt.
    const auto andereArt = [&](const Starter *s) { return art && s && s->art != *art; };
    for (const Turnier &x : v.turniere) {
        if (!gleicherNummernkreis(v, x, t))
            continue;
        for (const Meldung &m : x.meldungen)
            if (m.startnummer == nummer && m.starterId != starterId
                && (!andereArt(findeStarter(v, m.starterId)) || meldungVon(x, starterId)))
                return false;
    }
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        for (const Starter &s : v.starter)
            if (s.globaleNummer == nummer && s.id != starterId && !andereArt(&s))
                return false;
    return true;
}

bool starterartMoeglich(const Veranstaltung &v, int starterId, StarterArt art)
{
    for (const Turnier &t : v.turniere)
        if (const Meldung *m = meldungVon(t, starterId);
            m && m->startnummer > 0 && !startnummerFrei(v, t, m->startnummer, starterId, art))
            return false;
    const Starter *s = findeStarter(v, starterId);
    return !s || v.startnummernModus != StartnummernModus::Einheitlich || s->globaleNummer <= 0
           || startnummerFrei(v, Turnier{}, s->globaleNummer, starterId, art);
}

bool brauchtNeueNummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Starter *s = findeStarter(v, starterId);
        s && v.startnummernModus == StartnummernModus::Einheitlich && s->globaleNummer > 0
        && startnummerFrei(v, t, s->globaleNummer, starterId))
        return false;
    return std::none_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        return m && m->startnummer > 0 && startnummerFrei(v, t, m->startnummer, starterId);
    });
}

namespace {

// Die Nummer, die der Starter im selben Nummernkreis schon trägt; 0 = keine, die hier frei ist.
int getrageneNummer(const Veranstaltung &v, const Turnier &t, const Starter *starter, int starterId)
{
    if (starter && v.startnummernModus == StartnummernModus::Einheitlich && starter->globaleNummer > 0
        && startnummerFrei(v, t, starter->globaleNummer, starterId))
        return starter->globaleNummer;
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return 0;
    for (const Turnier &x : v.turniere)
        if (const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
            m && m->startnummer > 0 && startnummerFrei(v, t, m->startnummer, starterId))
            return m->startnummer;
    return 0;
}

} // namespace

int naechsteStartnummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Meldung *m = meldungVon(t, starterId); m && m->startnummer > 0)
        return m->startnummer;
    const Starter *starter = findeStarter(v, starterId);
    if (const int n = getrageneNummer(v, t, starter, starterId))
        return n;

    const StarterArt art = starter ? starter->art : StarterArt::Paar;
    const bool wdsf = verbandDesTurniers(t) == Verband::WDSF || tanztWdsfTurnier(v, t, starterId);
    // Umgemeldet: die gemerkte Nummer (meldeAb), sie ist vielleicht schon gedruckt.
    if (const int alt = starter && v.startnummernModus == StartnummernModus::JeTag ? starter->globaleNummer : 0;
        alt > 0 && (!wdsf || imWdsfBereich(alt)) && startnummerFrei(v, t, alt, starterId))
        return alt;
    const std::set<int> vergeben = vergebeneNummern(v, t, art);
    if (wdsf)
        if (const int n = freieWdsfNummer(v, t, starterId, vergeben))
            return n;
    const bool getrennt = v.startnummernWdsfZuerst && v.startnummernModus != StartnummernModus::JeTurnier;
    const bool abUebrige = getrennt && kreisHatWdsf(v, t, art);
    if (v.startnummernDreistellig && !abUebrige)
        if (const int n = freiIn(v, t, starterId, vergeben, kDreistelligVon, kDreistelligBis))
            return n;
    const int ab = abUebrige ? v.startnummernUebrigeAb : 1;
    int n = std::max(ab, vergeben.empty() ? 1 : *vergeben.rbegin() + 1);
    while (!startnummerFrei(v, t, n, starterId))
        ++n;
    return n;
}

int freieWdsfNummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    return freieWdsfNummer(v, t, starterId, vergebeneNummern(v, t, s ? s->art : StarterArt::Paar));
}

Meldung &melde(Veranstaltung &v, Turnier &t, int starterId)
{
    Turnier &ort = meldeort(v, t);
    if (Meldung *m = meldungVon(ort, starterId))
        return *m;
    Meldung m;
    m.starterId = starterId;
    if (ort.kombination.gesetzt())
        for (Turnier &p : v.turniere)
            if (std::find(ort.kombination.mitTurnierIds.begin(), ort.kombination.mitTurnierIds.end(), p.id) != ort.kombination.mitTurnierIds.end())
                if (Meldung *liegt = meldungVon(p, starterId)) { // aus einer älteren Datei: einmal in der Kombination genügt
                    if (&p != &t)
                        return *liegt;
                    m = *liegt;
                    entferneMeldung(p, starterId);
                    if (!startnummerFrei(v, ort, m.startnummer, starterId))
                        m.startnummer = 0;
                    break;
                }
    if (&ort != &t)
        m.ursprungTurnierId = t.id;
    ort.meldungen.push_back(m); // zuerst eintragen: Ob ein WDSF-Turnier getanzt wird, sagt beim Partner der Ursprung
    Meldung &neu = ort.meldungen.back();
    if (neu.startnummer == 0)
        neu.startnummer = naechsteStartnummer(v, ort, starterId);
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        if (Starter *s = findeStarter(v, starterId); s && s->globaleNummer == 0)
            s->globaleNummer = neu.startnummer;
    return neu;
}

bool setzeStartnummer(Veranstaltung &v, Turnier &t, int starterId, int nummer)
{
    if (!startnummerFrei(v, t, nummer, starterId))
        return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier) {
        if (Meldung *m = meldungVon(t, starterId)) {
            ersetzeInRunden(t, m->startnummer, nummer);
            m->startnummer = nummer;
        }
        return true;
    }
    for (Turnier &x : v.turniere) {
        Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        if (m) {
            ersetzeInRunden(x, m->startnummer, nummer);
            m->startnummer = nummer;
        }
    }
    if (Starter *s = findeStarter(v, starterId); s && v.startnummernModus == StartnummernModus::Einheitlich)
        s->globaleNummer = nummer;
    return true;
}

std::set<int> setzeStartnummern(Veranstaltung &v, Turnier &t, std::map<int, int> ziele)
{
    std::erase_if(ziele, [&](const auto &z) {
        const Meldung *m = meldungVon(t, z.first);
        return !m || z.second <= 0 || m->startnummer == z.second;
    });
    // Erst alle auf freie Zwischennummern, dann auf die Ziele. Liefert, wer sein Ziel nicht bekommt.
    const auto setze = [&ziele](Veranstaltung &x, Turnier &y) {
        int zwischen = 1000000;
        for (const auto &[id, nummer] : ziele) {
            while (!startnummerFrei(x, y, zwischen, id))
                ++zwischen;
            setzeStartnummer(x, y, id, zwischen++);
        }
        std::vector<int> offen;
        for (const auto &[id, nummer] : ziele)
            if (!setzeStartnummer(x, y, id, nummer))
                offen.push_back(id);
        return offen;
    };
    Veranstaltung basis; // nur, was die Nummern betrifft
    basis.datumVon = v.datumVon;
    basis.startnummernModus = v.startnummernModus;
    basis.starter = v.starter;
    basis.turniere = v.turniere;
    for (Turnier &x : basis.turniere)
        x.runden.clear();
    const auto index = static_cast<std::size_t>(&t - v.turniere.data());
    while (!ziele.empty()) {
        Veranstaltung probe = basis;
        const std::vector<int> offen = setze(probe, probe.turniere[index]);
        if (offen.empty())
            break;
        for (int id : offen) // behält seine Nummer und kann damit andere sperren: noch einmal
            ziele.erase(id);
    }
    setze(v, t);
    std::set<int> neu;
    for (const auto &[id, nummer] : ziele)
        neu.insert(id);
    return neu;
}

void entferneMeldung(Turnier &t, int starterId)
{
    const auto it = std::find_if(t.meldungen.begin(), t.meldungen.end(),
                                 [&](const Meldung &m) { return m.starterId == starterId; });
    if (it == t.meldungen.end())
        return;
    const int nummer = it->startnummer;
    t.meldungen.erase(it);
    std::erase(t.trickProbe, starterId);
    for (Runde &r : t.runden) {
        // Sonst erbt sie, wer die Nummer danach bekommt.
        const auto weg = [&](const auto &x) { return x.startnummer == nummer; };
        std::erase_if(r.schrittvermerke, weg);
        std::erase_if(r.trickvermerke, weg);
        std::erase_if(r.zettelsummen, weg);
        std::erase_if(r.ajs.wertungen, weg);
        std::erase_if(r.ajs.abzuege, weg);
        std::erase(r.direktWeiter, nummer);
        const auto p = std::find(r.startnummern.begin(), r.startnummern.end(), nummer);
        if (p == r.startnummern.end())
            continue;
        const auto i = p - r.startnummern.begin();
        r.startnummern.erase(p);
        gibPhaseFrei(r); // Starterfeld geändert: neu ableiten (Regel-Engine Schritt 6)
        for (auto &tanz : r.wertungen)
            if (i < static_cast<std::ptrdiff_t>(tanz.size()))
                tanz.erase(tanz.begin() + i);
        if (i < static_cast<std::ptrdiff_t>(r.kreuzsummen.size()))
            r.kreuzsummen.erase(r.kreuzsummen.begin() + i);
        std::erase_if(r.ausfaelle, [&](const Rundenausfall &a) { return a.startnummer == nummer; });
        std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.startnummer == nummer; });
        // Aus den Gruppen streichen, die übrigen bleiben: sonst passt die Auslosung nicht mehr.
        for (auto &tanz : r.auslosung.gruppen) {
            for (auto &gruppe : tanz)
                std::erase(gruppe, nummer);
            std::erase_if(tanz, [](const auto &gruppe) { return gruppe.empty(); });
        }
    }
}

bool meldeAb(Veranstaltung &v, Turnier &t, int starterId)
{
    if (!teilnahmeGesperrt(v, t, starterId).empty())
        return false;
    if (v.startnummernModus == StartnummernModus::JeTag)
        if (const Meldung *m = meldungVon(t, starterId); m && m->startnummer > 0)
            if (Starter *s = findeStarter(v, starterId))
                s->globaleNummer = m->startnummer;
    entferneMeldung(t, starterId);
    return true;
}

void uebernimmStarternummern(Veranstaltung &v)
{
    std::map<int, int> gemeldet;
    for (const Turnier &t : v.turniere)
        for (const Meldung &m : t.meldungen)
            if (m.startnummer > 0)
                gemeldet[m.starterId] = m.startnummer;
    std::set<std::pair<StarterArt, int>> belegt;
    for (Starter &s : v.starter)
        if (const auto g = gemeldet.find(s.id); g != gemeldet.end()) {
            s.globaleNummer = g->second;
            belegt.emplace(s.art, g->second);
        }
    for (Starter &s : v.starter)
        if (s.globaleNummer > 0 && !gemeldet.contains(s.id) && !belegt.emplace(s.art, s.globaleNummer).second)
            s.globaleNummer = 0;
}

bool nummernPassenZu(const Veranstaltung &v, StartnummernModus modus)
{
    std::map<std::pair<std::string, int>, int> nummerVon;               // Tag, Starter → Nummer
    std::map<std::tuple<std::string, StarterArt, int>, int> starterMit; // Tag, Art, Nummer → Starter
    const auto pruefe = [&](const std::string &tag, int starterId, int nummer) {
        if (nummer <= 0)
            return true;
        const Starter *s = findeStarter(v, starterId);
        const auto a = nummerVon.emplace(std::pair(tag, starterId), nummer).first;
        const auto b = starterMit.emplace(std::tuple(tag, s ? s->art : StarterArt::Paar, nummer), starterId).first;
        return a->second == nummer && b->second == starterId;
    };
    if (modus == StartnummernModus::Einheitlich)
        for (const Starter &s : v.starter)
            if (!pruefe({}, s.id, s.globaleNummer))
                return false;
    for (const Turnier &t : v.turniere) {
        std::set<int> imTurnier;
        const std::string tag = modus == StartnummernModus::JeTag ? nummerntag(v, t) : std::string();
        for (const Meldung &m : t.meldungen) {
            if (m.startnummer > 0 && !imTurnier.insert(m.startnummer).second)
                return false;
            if (modus != StartnummernModus::JeTurnier && !pruefe(tag, m.starterId, m.startnummer))
                return false;
        }
    }
    return true;
}

bool einheitlichMoeglich(const Veranstaltung &v) { return nummernPassenZu(v, StartnummernModus::Einheitlich); }

bool wdsfNummerUnzulaessig(const Veranstaltung &v, const Turnier &t, int starterId)
{
    const Meldung *m = meldungVon(t, starterId);
    return m && m->startnummer > 0 && !zulaessigIn(t, m->startnummer) && wdsfMeldung(v, t, *m);
}

std::string wdsfNummernHinweis(const Veranstaltung &v, const Turnier &t)
{
    std::map<int, int> falsch; // Nummer → Starter
    for (const Meldung &m : t.meldungen)
        if (m.startnummer > 0 && !zulaessigIn(t, m.startnummer) && wdsfMeldung(v, t, m))
            falsch.emplace(m.startnummer, m.starterId);
    if (falsch.empty())
        return {};
    std::vector<std::string> liste;
    for (const auto &[nr, id] : falsch)
        liste.push_back(std::to_string(nr));
    const std::string text = satz("WDSF-Turnier: Startnummern müssen zwischen %1 und %2 liegen (WDSF Rules D.4.5). Zu ändern: %3.",
                                  kWdsfStartnummerVon, kWdsfStartnummerBis, aufzaehlung(liste, 8, ", "));
    const int frei = freieWdsfNummer(v, t, falsch.begin()->second);
    return text + " " + (frei > 0 ? satz("Nächste freie Nummer: %1.", frei) : satz("Dort ist keine Nummer mehr frei."));
}

namespace {

// Nummern dieses Turniers gegen die der anderen im selben Nummernkreis.
class Nummernabgleich
{
public:
    Nummernabgleich(const Veranstaltung &v, const Turnier &t) : m_v(v)
    {
        for (const Starter &s : v.starter)
            m_arten.emplace(s.id, s.art);
        for (const Meldung &m : t.meldungen)
            if (m.startnummer > 0) {
                m_nummerVon.emplace(m.starterId, m.startnummer);
                m_starterMit.emplace(std::pair(artVon(m.starterId), m.startnummer), m.starterId);
            }
        for (const Turnier &x : v.turniere)
            if (&x != &t && gleicherNummernkreis(v, x, t))
                for (const Meldung &m : x.meldungen)
                    vergleiche(m);
    }

    std::vector<std::string> konflikte() const
    {
        std::vector<std::string> liste;
        for (const auto &[id, nummern] : m_mehrere) {
            std::vector<std::string> l;
            for (int n : nummern)
                l.push_back(std::to_string(n));
            liste.push_back(satz("%1 hat die Nummern %2", nameVon(m_v, id), aufzaehlung(l, 4, ", ")));
        }
        for (const auto &[schluessel, starter] : m_geteilt) {
            std::vector<std::string> l;
            for (int id : starter)
                l.push_back(nameVon(m_v, id));
            liste.push_back(satz("Nr. %1 tragen %2", schluessel.first, aufzaehlung(l, 4, "; ")));
        }
        return liste;
    }

private:
    StarterArt artVon(int id) const
    {
        const auto a = m_arten.find(id);
        return a == m_arten.end() ? StarterArt::Paar : a->second;
    }

    void vergleiche(const Meldung &m)
    {
        if (m.startnummer <= 0)
            return;
        if (const auto n = m_nummerVon.find(m.starterId); n != m_nummerVon.end() && n->second != m.startnummer)
            m_mehrere[m.starterId].insert({n->second, m.startnummer});
        const StarterArt art = artVon(m.starterId);
        if (const auto s = m_starterMit.find(std::pair(art, m.startnummer)); s != m_starterMit.end() && s->second != m.starterId)
            m_geteilt[{m.startnummer, art}].insert({s->second, m.starterId});
    }

    const Veranstaltung &m_v;
    std::map<int, StarterArt> m_arten;
    std::map<int, int> m_nummerVon; // Starter dieses Turniers → Nummer
    std::map<std::pair<StarterArt, int>, int> m_starterMit;
    std::map<int, std::set<int>> m_mehrere;                        // Starter → seine Nummern
    std::map<std::pair<int, StarterArt>, std::set<int>> m_geteilt; // Nummer, Art → Starter
};

} // namespace

std::string nummernkonfliktHinweis(const Veranstaltung &v, const Turnier &t)
{
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return {};
    const std::vector<std::string> liste = Nummernabgleich(v, t).konflikte();
    if (liste.empty())
        return {};
    const std::string text = aufzaehlung(liste, 4, " · ");
    return v.startnummernModus == StartnummernModus::JeTag
               ? satz("Startnummern passen am Turniertag nicht zusammen: %1. In der Startliste des Turniers ändern oder unter „Starter“ "
                      "alle neu vergeben.",
                      text)
               : satz("Startnummern passen in der Veranstaltung nicht zusammen: %1. In der Startliste des Turniers ändern oder unter "
                      "„Starter“ alle neu vergeben.",
                      text);
}

bool nummerStehtFest(const Veranstaltung &v, const Turnier &t, int starterId)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
        const Meldung *m = gleicherNummernkreis(v, x, t) ? meldungVon(x, starterId) : nullptr;
        return m && stehtFest(x, *m);
    });
}

namespace {

struct Teilnahme {
    std::vector<int> turniere;
    bool wdsf = false;
    std::set<int> feste; // Nummern, die bleiben; mehr als eine ist ein Widerspruch
    int fest() const { return feste.empty() ? 0 : *feste.begin(); }
};

// Turniere gemeinsamer Reichweite, in der Reihenfolge des Programms.
using Nummerngruppen = std::vector<std::pair<std::string, std::vector<int>>>;

Nummerngruppen nummerngruppen(const Veranstaltung &v)
{
    Nummerngruppen gruppen;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const std::string schluessel = v.startnummernModus == StartnummernModus::Einheitlich ? std::string()
                                       : v.startnummernModus == StartnummernModus::JeTurnier ? std::to_string(i)
                                                                                             : nummerntag(v, v.turniere[static_cast<size_t>(i)]);
        const auto g = std::find_if(gruppen.begin(), gruppen.end(), [&](const auto &x) { return x.first == schluessel; });
        if (g == gruppen.end())
            gruppen.push_back({schluessel, {i}});
        else
            g->second.push_back(i);
    }
    return gruppen;
}

// Vergibt die Nummern einer Gruppe. Ein Fehlertext heißt: Nichts davon gilt.
class Gruppenvergabe
{
public:
    Gruppenvergabe(const Veranstaltung &v, const std::string &schluessel, const std::vector<int> &indizes)
        : m_v(v), m_einheitlich(v.startnummernModus == StartnummernModus::Einheitlich), m_jeTurnier(v.startnummernModus == StartnummernModus::JeTurnier),
          m_schluessel(schluessel), m_indizes(indizes)
    {
        for (int i : indizes) {
            const Turnier &t = v.turniere[static_cast<size_t>(i)];
            for (const Meldung &m : t.meldungen) {
                Teilnahme &x = m_teilnahmen[m.starterId];
                x.turniere.push_back(i);
                x.wdsf = x.wdsf || wdsfMeldung(v, t, m);
                if (stehtFest(t, m))
                    x.feste.insert(m.startnummer);
            }
        }
    }

    std::string vergib()
    {
        if (const std::vector<std::string> widerspruch = uebernimmFeste(); !widerspruch.empty())
            return satz("Die Nummern eingecheckter Starter und begonnener Turniere bleiben, widersprechen sich aber: %1. Bitte diese "
                        "Nummern zuerst in der Startliste angleichen oder „je Turnier“ vergeben. Es wurde nichts geändert.",
                        aufzaehlung(widerspruch, 5, "; "));
        std::vector<StarterArt> arten{StarterArt::Paar, StarterArt::Einzel, StarterArt::Team};
        if (m_jeTurnier)
            arten.resize(1); // ein Kreis für alle
        for (const StarterArt art : arten)
            if (std::string fehler = vergibKreis(art); !fehler.empty())
                return fehler;
        return {};
    }

    std::vector<Nummernkreisergebnis> kreise;
    std::map<std::pair<int, int>, int> neu; // Turnier, Starter → Nummer

private:
    using Liste = std::vector<std::pair<const Starter *, const Teilnahme *>>;

    void trageEin(const Starter &s, const Teilnahme &x, int nummer)
    {
        m_belegt[s.art].insert(nummer);
        for (int i : x.turniere) {
            m_belegtImTurnier[i].insert(nummer);
            neu[{i, s.id}] = nummer;
        }
    }

    // Erst alles, was bleibt, damit keine neue Nummer darauf fällt.
    std::vector<std::string> uebernimmFeste()
    {
        std::vector<std::string> widerspruch;
        for (const Starter &s : m_v.starter) {
            const auto x = m_teilnahmen.find(s.id);
            if (x == m_teilnahmen.end() || x->second.feste.empty())
                continue;
            if (x->second.feste.size() > 1) {
                std::vector<std::string> nummern;
                for (int n : x->second.feste)
                    nummern.push_back(std::to_string(n));
                widerspruch.push_back(satz("%1 hat die Nummern %2", anzeigename(s), aufzaehlung(nummern, 4, ", ")));
                continue;
            }
            const int nummer = x->second.fest();
            const int anderer = andererBesitzer(s, x->second, nummer);
            if (anderer != 0 && anderer != s.id) {
                widerspruch.push_back(satz("Nr. %1 tragen %2 und %3", nummer, nameVon(m_v, anderer), anzeigename(s)));
                continue;
            }
            trageEin(s, x->second, nummer);
        }
        return widerspruch;
    }

    int andererBesitzer(const Starter &s, const Teilnahme &x, int nummer)
    {
        int anderer = m_jeTurnier ? 0 : m_besitzerJeArt.emplace(std::pair(s.art, nummer), s.id).first->second;
        for (int i : x.turniere)
            if (const int b = m_besitzer.emplace(std::pair(i, nummer), s.id).first->second; b != s.id)
                anderer = b;
        return anderer;
    }

    std::string vergibKreis(StarterArt art)
    {
        Nummernkreisergebnis k;
        k.art = art;
        if (m_jeTurnier)
            k.turnier = m_indizes.front();
        else if (!m_einheitlich)
            k.tag = m_schluessel;
        Liste wdsf, uebrige, alle;
        for (const Starter &s : m_v.starter) {
            const auto x = m_teilnahmen.find(s.id);
            if (x == m_teilnahmen.end() || (!m_jeTurnier && s.art != art))
                continue;
            (x->second.wdsf ? wdsf : uebrige).emplace_back(&s, &x->second);
            alle.emplace_back(&s, &x->second);
        }
        if (alle.empty())
            return {};
        if (m_v.startnummernWdsfZuerst && !m_jeTurnier && !wdsf.empty()) {
            if (const int offen = vergibListe(k, wdsf, beginn(art, wdsf, kWdsfStartnummerVon), kWdsfStartnummerBis); offen > 0)
                return satz("%1 Starter tanzen WDSF-Turniere, das sind %2 mehr, als Nummern von %3 bis %4 frei sind.",
                            static_cast<int>(wdsf.size()), offen, kWdsfStartnummerVon, kWdsfStartnummerBis)
                       + " "
                       + (m_einheitlich ? satz("Abhilfe: unter „Veranstaltung“ die Nummern je Turniertag oder je Turnier vergeben.")
                                        : satz("Abhilfe: unter „Veranstaltung“ die Nummern je Turnier vergeben."));
            vergibListe(k, uebrige, std::max(1, m_v.startnummernUebrigeAb), kStartnummerMax);
        } else {
            vergibListe(k, alle, beginn(art, alle, wdsf.empty() ? 1 : kWdsfStartnummerVon), kStartnummerMax);
        }
        kreise.push_back(k);
        return {};
    }

    bool frei(const Starter &s, const Teilnahme &x, int nummer)
    {
        return !m_belegt[s.art].count(nummer)
               && std::none_of(x.turniere.begin(), x.turniere.end(), [&](int i) { return m_belegtImTurnier[i].count(nummer) > 0; });
    }

    // Rückgabe: wie viele keine Nummer bekommen haben.
    int vergibListe(Nummernkreisergebnis &k, const Liste &liste, int ab, int bis)
    {
        int n = ab, offen = 0;
        for (const auto &[s, x] : liste) {
            int nummer = x->fest();
            const bool bleibt = nummer > 0;
            if (bleibt) {
                ++k.behalten;
            } else {
                while (n <= bis && !frei(*s, *x, n))
                    ++n;
                if (n > bis) {
                    ++offen;
                    continue;
                }
                nummer = n++;
                trageEin(*s, *x, nummer);
            }
            nimmAuf(x->wdsf ? k.wdsf : k.uebrige, nummer, !bleibt);
        }
        return offen;
    }

    // Auf Wunsch ab 100, sofern alle ohne feste Nummer bis 999 Platz haben; sonst ab `sonst`.
    int beginn(StarterArt art, const Liste &liste, int sonst)
    {
        if (!m_v.startnummernDreistellig)
            return sonst;
        std::set<int> besetzt = m_belegt[art];
        int gesucht = 0;
        for (const auto &[s, x] : liste) {
            gesucht += x->fest() > 0 ? 0 : 1;
            for (int i : x->turniere)
                besetzt.insert(m_belegtImTurnier[i].begin(), m_belegtImTurnier[i].end());
        }
        const auto belegte = std::distance(besetzt.lower_bound(kDreistelligVon), besetzt.upper_bound(kDreistelligBis));
        return gesucht <= kDreistelligBis - kDreistelligVon + 1 - belegte ? kDreistelligVon : sonst;
    }

    const Veranstaltung &m_v;
    const bool m_einheitlich, m_jeTurnier;
    const std::string &m_schluessel;
    const std::vector<int> &m_indizes;
    std::map<int, Teilnahme> m_teilnahmen;
    std::map<StarterArt, std::set<int>> m_belegt;
    std::map<int, std::set<int>> m_belegtImTurnier;
    std::map<std::pair<int, int>, int> m_besitzer; // Turnier, Nummer → Starter
    std::map<std::pair<StarterArt, int>, int> m_besitzerJeArt;
};

} // namespace

Nummernvergabe vergebeStartnummern(Veranstaltung &v)
{
    Nummernvergabe e;
    std::map<std::pair<int, int>, int> neu; // Turnier, Starter → Nummer
    std::map<int, int> global;
    for (const auto &[schluessel, indizes] : nummerngruppen(v)) {
        Gruppenvergabe g(v, schluessel, indizes);
        if (std::string fehler = g.vergib(); !fehler.empty()) {
            e.kreise.clear();
            e.fehler = std::move(fehler);
            return e;
        }
        e.kreise.insert(e.kreise.end(), g.kreise.begin(), g.kreise.end());
        neu.insert(g.neu.begin(), g.neu.end());
    }
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        for (const auto &[schluessel, nummer] : neu)
            global[schluessel.second] = nummer;

    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i)
        for (Meldung &m : v.turniere[static_cast<size_t>(i)].meldungen)
            if (const auto n = neu.find({i, m.starterId}); n != neu.end())
                m.startnummer = n->second;
    // Nicht gemeldete Starter bekommen ihre Nummer erst mit der Meldung.
    for (Starter &s : v.starter) {
        const auto n = global.find(s.id);
        s.globaleNummer = n == global.end() ? 0 : n->second;
    }
    return e;
}

} // namespace tz

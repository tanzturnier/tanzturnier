// Geführter Ablauf: Zahl, Wechsel und Genehmigung des Wertungsgerichts, Gleichstand um Platz 1 (kern/ablauf.h).
#include "kern/ablauf.h"
#include "kern/ablauf_intern.h"
#include "kern/satz.h"
#include "kern/ajs.h"
#include "kern/stichrunde.h"
#include "kern/trickbegrenzung.h"

#include "kern/annahmen.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/checkin.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/partnerlosung.h"
#include "kern/personalplan.h"
#include "kern/fundstellen.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <charconv>
#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

namespace tz {

using namespace ablauf_intern;

// --- Steuerung -----------------------------------------------------------------

WrZahlPruefung wertungsrichterzahlImTurnier(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    const Turnierform *f = k.wettbewerbsart ? k.wettbewerbsart->turnierform(t.turnierform) : nullptr;
    // TAF: Die Zahl ist ein Hinweis (pruefeWertungsgericht), keine Sperre. Über Abweichungen entscheidet TAF (H.11).
    if (!f || verbandDesTurniers(t) == Verband::TAF)
        return {};
    return pruefeWertungsrichterzahl(static_cast<int>(t.wertungsrichterIds.size()), f->wertungsrichterZulaessig,
                                     f->wertungsrichterGenehmigungMoeglich, f->name, regelnDesTurniers(v, t));
}

std::string gleichstandPlatzEinsHinweis(const Regelwerk &fassung)
{
    // Stichrunde nur mit Platzbaustein aus der Regeldatei (kern/verfahren.h), wie stichrundenVorgesehen.
    const Auswertungsbaustein *stich = auswertungAusRegeldatei(fassung.regeln.verfahrenFuer("stichrunde"));
    if (!stich || !stich->werteTabelle)
        return fassung.regeln.zustaendig.gleichstandPlatzEins == "chairperson"
                   ? satz("Gleichstand um Platz 1 nach Skating: Das Regelwerk sieht keine Stichrunde vor; der Platz bleibt "
                          "geteilt (Entscheidung der Chairperson, Vermerk im Turnierbericht).")
                   : satz("Gleichstand um Platz 1 nach Skating: Das Regelwerk sieht keine Stichrunde vor; der Platz bleibt "
                          "geteilt.");
    if (fassung.regeln.zustaendig.gleichstandPlatzEins == "veranstalter")
        return satz(
            "Gleichstand um Platz 1 nach Skating: Der Veranstalter entscheidet über Stichrunde oder geteilten Platz (%1). "
            "Vorgabe ist der geteilte Platz; eine Stichrunde wird hier angesetzt, gewertet und im Turnierbericht vermerkt.",
            tsoFundstelle(fassung, Fundstelle::GleichstandPlatzEins));
    return satz("Vorgabe bei Gleichstand um Platz 1: geteilter Platz. Der Turnierleiter kann stattdessen eine Stichrunde "
                "ansetzen; sie wird hier gewertet und im Turnierbericht vermerkt.");
}

std::string gleichstandPlatzEinsVermerk(const Regelwerk &fassung)
{
    if (fassung.regeln.zustaendig.gleichstandPlatzEins == "veranstalter")
        return satz("Der Veranstalter hat bei Gleichstand um Platz 1 den geteilten Platz gewählt (%1).",
                    tsoFundstelle(fassung, Fundstelle::GleichstandPlatzEins));
    if (fassung.regeln.zustaendig.gleichstandPlatzEins == "chairperson")
        return satz("Gleichstand um Platz 1: der Platz bleibt geteilt (Chairperson).");
    return satz("Der Turnierleiter hat bei Gleichstand um Platz 1 den geteilten Platz gewählt.");
}

int aktiveWertungsrichter(const Turnier &t)
{
    const auto &aus = t.ablauf.ajsAusgefallen;
    return static_cast<int>(std::count_if(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(),
                                          [&](int id) { return std::find(aus.begin(), aus.end(), id) == aus.end(); }));
}

int stichrundeOhneWertungsrichter(const Turnier &t, int id)
{
    for (std::size_t i = 0; i < t.stichrunden.size(); ++i) {
        const Stichrunde &s = t.stichrunden[i];
        const std::vector<int> &ids = richterDerStichrunde(t, s);
        const auto it = std::find(ids.begin(), ids.end(), id);
        if (it == ids.end() || !stichrundeGewertet(s) || ids.size() <= static_cast<std::size_t>(kMindestWertungsrichter))
            continue;
        const auto w = static_cast<std::size_t>(it - ids.begin());
        for (const auto &tanz : s.wertungen)
            for (const auto &zeile : tanz)
                if (w < zeile.size() && zeile[w] == 0)
                    return static_cast<int>(i);
    }
    return -1;
}

static void streicheAusStichrunde(Turnier &t, Stichrunde &s, int id)
{
    std::vector<int> ids = richterDerStichrunde(t, s);
    const auto w = std::find(ids.begin(), ids.end(), id) - ids.begin();
    for (auto &tanz : s.wertungen)
        for (auto &zeile : tanz)
            if (w < static_cast<std::ptrdiff_t>(zeile.size()))
                zeile.erase(zeile.begin() + w);
    std::erase(ids, id);
    std::erase(s.erfassteZettel, id);
    for (Wrgruppe &g : s.wrGruppen)
        std::erase(g.wertungsrichterIds, id);
    s.wertungsrichterIds = std::move(ids);
}

// Wechsel ab gerichtswechselAbRunde, gemerkt für die Rücknahme.
static void wechsleGericht(Turnier &t, int altId, int neuId, const std::vector<int> &neu, const std::string &entschiedenVon = {})
{
    Gerichtswechsel w;
    w.altId = altId;
    w.neuId = neuId;
    w.abRunde = gerichtswechselAbRunde(t);
    w.vorher = t.wertungsrichterIds;
    w.nachher = neu;
    w.entschiedenVon = entschiedenVon;
    for (int i = w.abRunde; i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        Gerichtswechsel::Gruppen g{i, r.ajs.gruppen, {}};
        for (const Wrgruppe &x : r.wrGruppen)
            g.wr.push_back(x.wertungsrichterIds);
        if (!g.ajs.empty() || !g.wr.empty())
            w.gruppen.push_back(std::move(g));
    }
    if (const int i = stichrundeOhneWertungsrichter(t, altId); i >= 0 && std::find(neu.begin(), neu.end(), altId) == neu.end())
        streicheAusStichrunde(t, t.stichrunden[static_cast<std::size_t>(i)], altId);
    setzeWertungsrichter(t, neu);
    t.ablauf.gerichtswechsel.push_back(std::move(w));
}

// Der Ausfall von `id`, für den noch niemand eingerückt ist; sonst nullptr.
static const Gerichtswechsel *letzterAusfall(const Turnier &t, int id)
{
    const std::vector<int> offen = ausgefalleneOhneErsatz(t);
    if (std::find(offen.begin(), offen.end(), id) == offen.end())
        return nullptr;
    const auto &l = t.ablauf.gerichtswechsel;
    const auto w = std::find_if(l.rbegin(), l.rend(), [id](const Gerichtswechsel &x) { return x.altId == id; });
    return w == l.rend() ? nullptr : &*w;
}

// WR-Gruppen des ausgefallenen Wertungsrichters: vor seinem Ausfall gemerkt, sonst aus der letzten Runde vor `ab`.
static std::vector<std::vector<int>> wrGruppenVorAusfall(const Turnier &t, const Gerichtswechsel &ausfall, int ab)
{
    std::vector<std::vector<int>> gruppen;
    for (const Gerichtswechsel::Gruppen &g : ausfall.gruppen)
        if (!g.wr.empty())
            gruppen = g.wr;
    for (int i = std::min(ab, static_cast<int>(t.runden.size())) - 1; i >= 0 && gruppen.empty(); --i)
        for (const Wrgruppe &g : t.runden[static_cast<std::size_t>(i)].wrGruppen)
            gruppen.push_back(g.wertungsrichterIds);
    return gruppen;
}

bool setzeErsatzwertungsrichter(Turnier &t, int altId, int neuId, const std::string &entschiedenVon)
{
    const auto &ids = t.wertungsrichterIds;
    const auto drin = [](const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    const Gerichtswechsel *ausfall = letzterAusfall(t, altId);
    if (neuId <= 0 || neuId == altId || drin(ids, neuId) || (!drin(ids, altId) && !ausfall))
        return false;
    const int ab = gerichtswechselAbRunde(t);
    std::vector<int> neu = ids;
    std::vector<std::vector<int>> gruppen;
    if (!drin(ids, altId)) { // schon aus dem Gericht: an seiner früheren Stelle einrücken
        neu = wiederEingefuegt(neu, ausfall->vorher, altId);
        gruppen = wrGruppenVorAusfall(t, *ausfall, ab);
    }
    *std::find(neu.begin(), neu.end(), altId) = neuId;
    wechsleGericht(t, altId, neuId, neu, entschiedenVon);
    std::erase(t.ablauf.ajsAusgefallen, altId);
    for (auto i = static_cast<std::size_t>(ab); i < t.runden.size(); ++i) {
        Runde &r = t.runden[i];
        if (istAjsRunde(r))
            setzeAjsAusgefallen(r.ajs, altId, false);
        for (std::size_t k = 0; k < r.wrGruppen.size() && r.wrGruppen.size() == gruppen.size(); ++k)
            if (drin(gruppen[k], altId) && !drin(r.wrGruppen[k].wertungsrichterIds, neuId))
                r.wrGruppen[k].wertungsrichterIds.push_back(neuId);
    }
    return true;
}

bool nimmWertungsrichterHeraus(Turnier &t, int id)
{
    if (const int ri = t.ablauf.runde; ri >= 0 && ri < static_cast<int>(t.runden.size()) && istAjsRunde(t.runden[static_cast<std::size_t>(ri)])) {
        // Absolute Wertung: Er bleibt in seiner Gruppe und gilt als ausgefallen (Entscheidung AJS-A5), auch in den
        // folgenden Runden. Ohne ihn ergäben die Gruppen keine zulässige Besetzung.
        const auto &ids = t.wertungsrichterIds;
        if (std::find(ids.begin(), ids.end(), id) == ids.end() || aktiveWertungsrichter(t) <= kMindestWertungsrichter)
            return false;
        if (std::find(t.ablauf.ajsAusgefallen.begin(), t.ablauf.ajsAusgefallen.end(), id) != t.ablauf.ajsAusgefallen.end())
            return false;
        wechsleGericht(t, id, 0, std::vector<int>(ids));
        t.ablauf.ajsAusgefallen.push_back(id);
        for (std::size_t i = static_cast<std::size_t>(t.ablauf.gerichtswechsel.back().abRunde); i < t.runden.size(); ++i)
            if (istAjsRunde(t.runden[i]))
                setzeAjsAusgefallen(t.runden[i].ajs, id, true);
        return true;
    }
    std::vector<int> neu = t.wertungsrichterIds;
    if (std::erase(neu, id) == 0 || neu.size() < static_cast<std::size_t>(kMindestWertungsrichter))
        return false;
    wechsleGericht(t, id, 0, neu);
    return true;
}

const Gerichtswechsel *letzterGerichtswechsel(const Turnier &t)
{
    const auto &l = t.ablauf.gerichtswechsel;
    return !l.empty() && l.back().nachher == t.wertungsrichterIds ? &l.back() : nullptr;
}

std::string gerichtswechselRuecknahmeGesperrt(const Turnier &t)
{
    const Gerichtswechsel *w = letzterGerichtswechsel(t);
    if (!w)
        return satz("Es gibt keinen Ausfall oder Ersatz, der sich zurücknehmen lässt.");
    if (const int g = w->gestrichen.runde; g >= 0 && g < static_cast<int>(t.runden.size())
        && (t.ablauf.runde != g || !t.runden[static_cast<std::size_t>(g)].beendet.empty()))
        return satz("Rücknahme gesperrt: %1 ist mit dem geänderten Wertungsgericht schon ausgewertet.", rundenName(t, g));
    if (gerichtswechselAbRunde(t) > w->abRunde)
        return satz("Rücknahme gesperrt: Mit dem geänderten Wertungsgericht ist schon etwas erfasst (%1).",
                    rundenName(t, w->abRunde));
    std::vector<int> ohneIhn = w->vorher; // aus einer Stichrunde gestrichen
    std::erase(ohneIhn, w->altId);
    for (const Stichrunde &s : t.stichrunden)
        if (const auto &ids = richterDerStichrunde(t, s); stichrundeGewertet(s) && (ids == w->nachher || ids == ohneIhn))
            return satz("Rücknahme gesperrt: Mit dem geänderten Wertungsgericht ist schon etwas erfasst (%1).", stichrundenName(s));
    return {};
}

static bool nurLeerraum(const std::string &s) { return s.find_first_not_of(" \t\n") == std::string::npos; }

// Das Gericht mit dem Ersatz, in dem der Ausgefallene wieder fehlt; bei absoluter Wertung steht er als ausgefallen darin.
static std::vector<int> gerichtOhneErsatz(const Gerichtswechsel &w, bool ajs)
{
    std::vector<int> gericht = w.nachher;
    const auto stelle = std::find(gericht.begin(), gericht.end(), w.neuId);
    if (stelle != gericht.end() && ajs)
        *stelle = w.altId;
    else if (stelle != gericht.end())
        gericht.erase(stelle);
    return gericht;
}

// Einteilung der Wertungsrichter in Gruppen, wie sie vor dem Wechsel war.
static void stelleGruppenWiederHer(Turnier &t, const Gerichtswechsel &w)
{
    for (int i = w.abRunde; i < static_cast<int>(t.runden.size()); ++i) {
        Runde &r = t.runden[static_cast<std::size_t>(i)];
        const auto g = std::find_if(w.gruppen.begin(), w.gruppen.end(), [i](const Gerichtswechsel::Gruppen &x) { return x.runde == i; });
        if (g != w.gruppen.end()) {
            if (r.ajs.gruppen.size() == g->ajs.size())
                r.ajs.gruppen = g->ajs;
            if (r.wrGruppen.size() == g->wr.size())
                for (std::size_t k = 0; k < g->wr.size(); ++k)
                    r.wrGruppen[k].wertungsrichterIds = g->wr[k];
        } else if (i > 0) { // erst nach dem Wechsel angelegt: Einteilung der Vorgängerrunde, wie beim Anlegen
            const Runde &davor = t.runden[static_cast<std::size_t>(i) - 1];
            if (!r.ajs.gruppen.empty() && davor.ajs.gruppen.size() == r.ajs.gruppen.size())
                r.ajs.gruppen = ajsGruppenImGericht(davor.ajs.gruppen, effektiveWertungsrichter(t, davor), w.vorher);
        }
    }
}

static void markiereAjsAusfall(Turnier &t, const Gerichtswechsel &w, bool ausgefallen)
{
    for (std::size_t i = static_cast<std::size_t>(std::max(0, w.abRunde)); i < t.runden.size(); ++i)
        if (istAjsRunde(t.runden[i]))
            setzeAjsAusgefallen(t.runden[i].ajs, w.altId, ausgefallen);
}

static std::string ruecknahmeText(const Veranstaltung &v, const Gerichtswechsel &w, const std::string &begruendung, const std::string &entschiedenVon)
{
    const auto name = [&v](int id) {
        const Wertungsrichter *x = findeWertungsrichter(v, id);
        return x ? x->kennung + " " + x->name : std::to_string(id);
    };
    std::string text = w.neuId ? satz("Ersatz von Wertungsrichter %1 durch %2 zurückgenommen; das bisherige Wertungsgericht gilt wieder",
                                      name(w.altId), name(w.neuId))
                               : satz("Ausfall von Wertungsrichter %1 zurückgenommen; das bisherige Wertungsgericht gilt wieder", name(w.altId));
    if (!nurLeerraum(entschiedenVon))
        text += satz(". Entschieden von: %1", entschiedenVon);
    return text + satz(". Begründung: %1", begruendung);
}

bool nimmGerichtswechselZurueck(const Veranstaltung &v, Turnier &t, const std::string &jetzt, const std::string &begruendung,
                                const std::string &entschiedenVon)
{
    if (!gerichtswechselRuecknahmeGesperrt(t).empty() || nurLeerraum(begruendung)
        || (!t.ablauf.gerichtswechsel.back().entschiedenVon.empty() && nurLeerraum(entschiedenVon)))
        return false;
    Gerichtswechsel w = t.ablauf.gerichtswechsel.back();
    t.ablauf.gerichtswechsel.pop_back();
    // Für einen Ausgefallenen eingerückt: Er ist wieder ausgefallen, bei absoluter Wertung in seiner Gruppe, sonst nicht im
    // Gericht. Es zählt die jetzige Runde, sie kann nach dem Einrücken umgestellt worden sein.
    const int laufend = std::min(std::max(t.ablauf.runde, w.abRunde), static_cast<int>(t.runden.size()) - 1);
    const bool wiederAusgefallen = w.neuId && letzterAusfall(t, w.altId);
    const bool ajsAusfall = wiederAusgefallen && laufend >= 0 && istAjsRunde(t.runden[static_cast<std::size_t>(laufend)]);
    const bool kette = !t.ablauf.gerichtswechsel.empty() && t.ablauf.gerichtswechsel.back().nachher == w.vorher;
    if (wiederAusgefallen)
        w.vorher = gerichtOhneErsatz(w, ajsAusfall);
    setzeWertungsrichter(t, w.vorher);
    stelleGruppenWiederHer(t, w);
    if (!w.neuId && std::erase(t.ablauf.ajsAusgefallen, w.altId) > 0)
        markiereAjsAusfall(t, w, false);
    if (ajsAusfall) {
        t.ablauf.ajsAusgefallen.push_back(w.altId);
        markiereAjsAusfall(t, w, true);
    }
    if (wiederAusgefallen && kette)
        stimmeGerichtswechselAb(t); // sein Ausfall bleibt danach auch zurücknehmbar
    stelleGestrichenesWiederHer(t, w.gestrichen, w.altId);
    vermerke(t, jetzt, "Wertungsgericht", ruecknahmeText(v, w, begruendung, entschiedenVon));
    return true;
}

bool genehmigungWrZahlBestaetigt(const Turnier &t)
{
    const int n = static_cast<int>(t.wertungsrichterIds.size()), fuer = t.ablauf.genehmigteZahl;
    return t.ablauf.abweichungGenehmigt && t.ablauf.genehmigungDurch.find_first_not_of(" \t") != std::string::npos
           && (fuer > 0 ? fuer == n : n % 2 != 0);
}

std::string genehmigungsFundstelle(const Turnier &t, const Regelwerk &regeln)
{
    return genehmigungsFundstelle(regeln, geradeWertungsrichterzahlVorgesehen(t) && !istBreitensportwettbewerb(t));
}

bool wrZahlGeduldet(const Turnier &t)
{
    return wertungsgerichtGesperrt(t) || (t.ablauf.schritt != Ablaufschritt::Pruefung && t.ablauf.schritt != Ablaufschritt::Checkin);
}

std::optional<Starthindernis> wrZahlHindernis(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    const auto sperrt = [](Startthema thema, std::string text) { return Starthindernis{thema, Hindernisart::Blockiert, std::move(text)}; };
    if (wrZahlGeduldet(t))
        return std::nullopt;
    if (t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter))
        return sperrt(Startthema::Wertungsgericht, satz("Es braucht mindestens drei Wertungsrichter."));
    const WrZahlPruefung z = wertungsrichterzahlImTurnier(v, t, k);
    if (z.status == WrZahl::Unzulaessig)
        return sperrt(Startthema::Wertungsgericht, z.text);
    if (z.status == WrZahl::InOrdnung || genehmigungWrZahlBestaetigt(t))
        return std::nullopt;
    const std::string stelle = genehmigungsFundstelle(t, regelnDesTurniers(v, t));
    const std::string text = static_cast<int>(t.wertungsrichterIds.size()) > k.sollWertungsrichter && geradeWertungsrichterzahlVorgesehen(t)
                                 ? satz("Mehr Wertungsrichter als vorgesehen: Genehmigung nach %1 bestätigen (wer, wann).", stelle)
                                 : satz("Weniger Wertungsrichter als vorgesehen: Genehmigung nach %1 bestätigen (wer, wann).", stelle);
    // Der Kasten zum Eintragen steht nur in der Prüfung.
    return sperrt(Startthema::Genehmigung,
                  t.ablauf.schritt == Ablaufschritt::Checkin ? satz("%1 Das geht mit „Zurück“ in der Prüfung vor dem Start.", text) : text);
}

void bestaetigeGenehmigungWrZahl(Turnier &t, const std::string &jetzt, const std::string &durch,
                                 const Regelwerk &regeln)
{
    t.ablauf.abweichungGenehmigt = true;
    t.ablauf.genehmigungDurch = durch;
    t.ablauf.genehmigteZahl = static_cast<int>(t.wertungsrichterIds.size());
    vermerke(t, jetzt, "Wertungsgericht",
             satz("Abweichende Zahl von %1 Wertungsrichtern genehmigt (%2): %3", t.wertungsrichterIds.size(),
                  genehmigungsFundstelle(t, regeln), durch));
}

void widerrufeGenehmigungWrZahl(Turnier &t, const std::string &jetzt)
{
    if (!t.ablauf.abweichungGenehmigt && t.ablauf.genehmigungDurch.empty())
        return;
    t.ablauf.abweichungGenehmigt = false;
    vermerke(t, jetzt, "Wertungsgericht", satz("Bestätigung der Genehmigung der Wertungsrichterzahl zurückgenommen."));
}

} // namespace tz

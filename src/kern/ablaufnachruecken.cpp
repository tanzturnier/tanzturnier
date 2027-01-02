// Geführter Ablauf: Nachrücken, Rückzug, Tanzfolge und Streichen in der laufenden Runde (kern/ablauf.h).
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

// --- Hilfen --------------------------------------------------------------------

std::vector<int> nachrueckKandidaten(const Turnier &t, int ri)
{
    std::vector<int> k;
    if (ri < 1 || ri >= static_cast<int>(t.runden.size()))
        return k;
    // F5: Beim DTV bleibt der Platz frei. Nur für Dateien von früher gibt es dort noch Nachgerückte.
    if (verbandDesTurniers(t) == Verband::DTV)
        return k;
    // TAF-A38: Fehlt in einer Begegnung ein Gegner, kommt der andere kampflos weiter; der Verlierer der vorigen kehrt nicht zurück.
    if (t.runden[static_cast<std::size_t>(ri)].begegnungen && verbandDesTurniers(t) == Verband::TAF)
        return k;
    // WDSF HB 1.22: Bei einem Rückzug rückt niemand nach; ohne Rückzug entscheidet die Chairperson.
    if (verbandDesTurniers(t) == Verband::WDSF) {
        for (int i : {ri - 1, ri}) // „Paar zieht zurück“ vermerkt den Rückzug in der Runde selbst
            for (const Rundenausfall &a : t.runden[static_cast<std::size_t>(i)].ausfaelle)
                if (a.art != Ausfallart::Disqualifikation)
                    return k;
    }
    const auto aus = ausgeschiedenePaare(t, ri - 1);
    const auto &feld = t.runden[static_cast<size_t>(ri)].startnummern;
    const std::vector<int> dq = disqualifizierte(t); // Disqualifizierte rücken nie nach
    const std::vector<int> da = antretendePaare(t.runden[static_cast<std::size_t>(ri) - 1]); // und nicht, wer dort nicht antrat
    int platz = -1;
    for (const auto &p : aus) {
        if (std::find(feld.begin(), feld.end(), p.startnummer) != feld.end()
            || std::find(dq.begin(), dq.end(), p.startnummer) != dq.end()
            || std::find(da.begin(), da.end(), p.startnummer) == da.end())
            continue;
        if (platz < 0)
            platz = p.platzVon;
        if (p.platzVon != platz)
            break;
        k.push_back(p.startnummer);
    }
    return k;
}

void rueckeNach(Turnier &t, int ri, const std::vector<int> &nummern)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    Runde &r = t.runden[static_cast<size_t>(ri)];
    std::vector<int> neu = r.startnummern;
    for (int n : nummern)
        if (std::find(neu.begin(), neu.end(), n) == neu.end()) {
            neu.push_back(n);
            r.nachgerueckt.push_back({n, 0});
        }
    std::sort(neu.begin(), neu.end());
    // Wertungen und Kreuzsummen nach Startnummer umsortieren.
    std::map<int, size_t> alt;
    for (size_t i = 0; i < r.startnummern.size(); ++i)
        alt[r.startnummern[i]] = i;
    for (auto &tanz : r.wertungen) {
        std::vector<std::vector<int>> zeilen(neu.size());
        for (size_t i = 0; i < neu.size(); ++i) {
            auto it = alt.find(neu[i]);
            if (it != alt.end() && it->second < tanz.size())
                zeilen[i] = tanz[it->second];
        }
        tanz = std::move(zeilen);
    }
    if (!r.kreuzsummen.empty()) {
        std::vector<int> s(neu.size(), -1);
        for (size_t i = 0; i < neu.size(); ++i) {
            auto it = alt.find(neu[i]);
            if (it != alt.end() && it->second < r.kreuzsummen.size())
                s[i] = r.kreuzsummen[it->second];
        }
        r.kreuzsummen = std::move(s);
    }
    r.startnummern = std::move(neu);
    if (r.bezeichnung.empty()) // vom Ablauf gesetzte Phase (Schema 2) bleibt
        gibPhaseFrei(r); // Starterfeld geändert: neu ableiten (Schritt 6)
    normalisiere(t);
}

void rueckeFuerNach(Turnier &t, int ri, int zurueck, int nachruecker)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    Rundenauslosung alt = t.runden[static_cast<size_t>(ri)].auslosung;
    rueckeNach(t, ri, {nachruecker});
    for (Nachruecker &n : t.runden[static_cast<size_t>(ri)].nachgerueckt)
        if (n.startnummer == nachruecker)
            n.fuer = zurueck;
    for (auto &tanz : alt.gruppen)
        for (auto &gruppe : tanz)
            std::replace(gruppe.begin(), gruppe.end(), zurueck, nachruecker);
    sortiereGruppen(alt.gruppen);
    t.runden[static_cast<size_t>(ri)].auslosung = std::move(alt);
}

void zieheVorRundeZurueck(Turnier &t, int ri, int startnummer, bool entschuldigt, int nachruecker)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    const std::vector<int> dq = disqualifizierteBis(t, ri);
    if (std::binary_search(dq.begin(), dq.end(), startnummer))
        return; // eine Disqualifikation wird nie durch einen Rückzug ersetzt
    Runde &r = t.runden[static_cast<size_t>(ri)];
    std::erase_if(r.ausfaelle, [startnummer](const Rundenausfall &x) { return x.startnummer == startnummer; });
    Rundenausfall a{startnummer, 0, Ausfallart::NichtAngetreten, entschuldigt, {}, {}};
    if (nachruecker <= 0 && hatAuslosung(r) && !r.einzelvortrag)
        for (auto &tanz : r.auslosung.gruppen) {
            int stand = -1;
            for (std::size_t g = 0; g < tanz.size(); ++g)
                if (tanz[g].size() > 1 && std::erase(tanz[g], startnummer) > 0) // eine Gruppe wird nie leer
                    stand = static_cast<int>(g);
            a.gruppen.push_back(stand);
        }
    r.ausfaelle.push_back(std::move(a));
    if (nachruecker > 0)
        rueckeFuerNach(t, ri, startnummer, nachruecker);
}

std::string paarFehltHindernis(const Turnier &t, int ri, int nr)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || erfassungsart(t.runden[static_cast<std::size_t>(ri)]) != Erfassungsart::Kreuze)
        return satz("Ein Paar lässt sich nur in einer Kreuzrunde nachtragen.");
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end())
        return satz("Nr. %1 steht schon in der Runde.", nr);
    if (std::find(r.direktWeiter.begin(), r.direktWeiter.end(), nr) != r.direktWeiter.end())
        return satz("Nr. %1 ist direkt qualifiziert und tanzt die Hoffnungsrunde nicht.", nr);
    const auto m = std::find_if(t.meldungen.begin(), t.meldungen.end(), [nr](const Meldung &x) { return x.startnummer == nr; });
    if (nr <= 0 || m == t.meldungen.end() || m->status == Meldestatus::Abgemeldet)
        return satz("Nr. %1 ist in diesem Turnier nicht gemeldet.", nr);
    const std::vector<int> dq = disqualifizierte(t);
    if (std::find(dq.begin(), dq.end(), nr) != dq.end()) // R4-BC-2
        return satz("Nr. %1 ist disqualifiziert und tanzt nicht mehr mit.", nr);
    return {};
}

std::string paarFehltHinweis(const Turnier &t, int ri, int nr)
{
    if (ri <= 0 || ri >= static_cast<int>(t.runden.size()) || istHoffnungsrunde(t, ri)) // dort tanzt gerade, wer noch nicht weiter ist
        return {};
    for (int i = ri - 1; i >= 0; --i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        const auto in = [nr](const std::vector<int> &l) { return std::find(l.begin(), l.end(), nr) != l.end(); };
        if (in(r.direktWeiter)) // an der Hoffnungsrunde vorbei qualifiziert
            return {};
        if (in(r.startnummern))
            return satz("Nr. %1 ist schon ausgeschieden (%2).", nr, rundenName(t, i));
    }
    return {};
}

bool nimmFehlendesPaarAuf(Turnier &t, int ri, int nr)
{
    if (!paarFehltHindernis(t, ri, nr).empty())
        return false;
    const std::vector<Nachruecker> nachgerueckt = t.runden[static_cast<std::size_t>(ri)].nachgerueckt;
    const Rundenauslosung alt = t.runden[static_cast<std::size_t>(ri)].auslosung;
    for (Meldung &m : t.meldungen)
        if (m.startnummer == nr && !startet(m))
            m.anwesenheit = Anwesenheit::Anwesend;
    rueckeNach(t, ri, {nr});
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    r.nachgerueckt = nachgerueckt; // es fehlte nur auf dem Bogen, nachgerückt ist es nicht
    if (!alt.gruppen.empty()) {
        r.auslosung = alt;
        passeRundenauslosungAn(t, r, r.startnummern);
        sortiereGruppen(r.auslosung.gruppen);
    }
    return true;
}

bool wertungGesperrt(const Turnier &t, const Runde &r, int wrId)
{
    const Verband verband = verbandDesTurniers(t);
    if (verband == Verband::DTV) // DTV 2014, 4.8: nur was am Gerät abgegeben ist, Papierzettel bleiben änderbar
        return std::any_of(r.digitalAbgegeben.begin(), r.digitalAbgegeben.end(), [&](int id) {
            return (wrId == 0 || id == wrId) && std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) != r.erfassteZettel.end();
        });
    if (verband == Verband::TAF)
        return false;
    return !r.beendet.empty()
           || (r.eingabe == Eingabeweg::Digital
               && std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), wrId) != r.erfassteZettel.end());
}

bool taenzeDerRundeWaehlbar(const Turnier &t, int ri)
{
    return ri >= 0 && ri < static_cast<int>(t.runden.size()) && verbandDesTurniers(t) == Verband::WDSF && t.taenze.size() == 5
           && istKreuzrunde(t.runden[static_cast<std::size_t>(ri)]);
}

std::string setzeTanzfolge(Turnier &t, int ri, const std::vector<std::string> &taenze)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return satz("Die Runde gibt es nicht.");
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<std::string> alt = effektiveTaenze(t, r);
    const bool dieselben = alt.size() == taenze.size() && std::is_permutation(alt.begin(), alt.end(), taenze.begin());
    if (!dieselben && !taenzeDerRundeWaehlbar(t, ri))
        return satz("Es müssen dieselben Tänze bleiben, nur die Reihenfolge ändert sich.");
    if (!dieselben) {
        const std::set<std::string> verschieden(taenze.begin(), taenze.end());
        if (verschieden.size() != taenze.size() || taenze.size() + 1 < t.taenze.size()
            || !std::all_of(taenze.begin(), taenze.end(), [&](const std::string &x) { return std::find(t.taenze.begin(), t.taenze.end(), x) != t.taenze.end(); }))
            return satz("In einer großen Vorrunde darf höchstens ein Tanz ausfallen.");
    }
    if (!ohneWertungen(r) || !r.ajs.wertungen.empty() || !r.ausfaelle.empty())
        return satz("Die Tanzfolge lässt sich nur ändern, bevor in der Runde etwas erfasst ist.");
    if (dieselben && r.auslosung.jeTanz && r.auslosung.gruppen.size() == alt.size()) { // die Gruppen gehören zum Tanz
        Auslosung neu;
        for (const std::string &tanz : taenze)
            neu.push_back(r.auslosung.gruppen[static_cast<std::size_t>(std::find(alt.begin(), alt.end(), tanz) - alt.begin())]);
        r.auslosung.gruppen = std::move(neu);
    }
    if (dieselben && r.ajs.tanzarten.size() == alt.size()) { // ebenso, ob er solo getanzt wird
        std::vector<AjsTanzart> neu;
        for (const std::string &tanz : taenze)
            neu.push_back(r.ajs.tanzarten[static_cast<std::size_t>(std::find(alt.begin(), alt.end(), tanz) - alt.begin())]);
        r.ajs.tanzarten = std::move(neu);
    }
    r.taenze = taenze == t.taenze ? std::vector<std::string>{} : taenze;
    if (!dieselben) { // andere Zahl der Tänze: Auslosung und Wertungstabelle neu
        r.auslosung = {};
        r.tanzwahlVon.clear();
        normalisiere(t);
    }
    return {};
}

std::vector<std::string> weggelasseneTaenze(const Turnier &t, const Runde &r)
{
    const std::vector<std::string> &da = effektiveTaenze(t, r);
    std::vector<std::string> l;
    for (const std::string &tanz : t.taenze)
        if (std::find(da.begin(), da.end(), tanz) == da.end())
            l.push_back(tanz);
    return l;
}

bool tanzWeglassenMoeglich(const Turnier &t, int ri)
{
    return ri >= 0 && ri < static_cast<int>(t.runden.size()) && verbandDesTurniers(t) == Verband::WDSF && t.taenze.size() == 5
           && istAuswahlrunde(t.runden[static_cast<std::size_t>(ri)]) && !t.runden[static_cast<std::size_t>(ri)].einzelvortrag;
}

std::vector<std::string> tanzWeglassenHinweise(const Turnier &t, int ri, const std::string &tanz, const Regelwerk &regeln)
{
    // Rules E.8.1.1; ältere Regeldateien ohne das Feld nennen dieselben Zahlen nicht.
    const Rundenregeln &rr = regeln.regeln.runden;
    const int kUeberPaare = rr.vierTaenzeAbPaare > 0 ? rr.vierTaenzeAbPaare - 1 : 60, kAlleAbRunde = rr.vierTaenzeAbPaare > 0 ? rr.alleTaenzeAb : 48;
    std::vector<std::string> l;
    if (tanz.empty() || !tanzWeglassenMoeglich(t, ri))
        return l;
    const int paare = std::max(static_cast<int>(std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return startet(m) && !nieGestartet(t, m.startnummer); })),
                               gestartetePaare(t, t.runden.front()));
    if (paare <= kUeberPaare)
        l.push_back(satz("Vier Tänze sind erst bei mehr als %1 Paaren vorgesehen, hier sind es %2 (WDSF Rules E.8.1.1).", kUeberPaare, paare));
    if (ri == 0)
        return l;
    const Runde &davor = t.runden[static_cast<std::size_t>(ri - 1)];
    if (planmaessigePaare(t, t.runden[static_cast<std::size_t>(ri)]) <= kAlleAbRunde) // durch Gleichstand können es mehr als 48 sein
        l.push_back(satz("Ab der Runde mit %1 Paaren sind alle fünf Tänze vorgesehen (WDSF Rules E.8.1.1).", kAlleAbRunde));
    const std::vector<std::string> vorher = weggelasseneTaenze(t, davor);
    if (std::find(vorher.begin(), vorher.end(), tanz) != vorher.end())
        l.push_back(satz("%1 fiel schon in der Runde davor weg; der ausgelassene Tanz soll wechseln (WDSF Rules E.8.1.1).", tanz));
    return l;
}

std::string faelligerTanz(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (!tanzWeglassenMoeglich(t, ri))
        return {};
    std::size_t stelle = t.taenze.size() - 1;
    for (int i = ri - 1; i >= 0; --i)
        if (const auto ohne = weggelasseneTaenze(t, t.runden[static_cast<std::size_t>(i)]); !ohne.empty()) {
            const auto zuletzt = static_cast<std::size_t>(std::find(t.taenze.begin(), t.taenze.end(), ohne.front()) - t.taenze.begin());
            stelle = (zuletzt + t.taenze.size() - 1) % t.taenze.size();
            break;
        }
    return tanzWeglassenHinweise(t, ri, t.taenze[stelle], regeln).empty() ? t.taenze[stelle] : std::string();
}

void vermerkeTanzwahl(Turnier &t, int ri, const std::string &tanz, const std::string &entschiedenVon, const std::string &jetzt, const Regelwerk &regeln)
{
    if (tanz.empty()) {
        vermerke(t, jetzt, "Chairperson", satz("%1: wieder alle Tänze", rundenName(t, ri)));
        return;
    }
    std::string text = satz("%1 ohne %2, entschieden von %3", rundenName(t, ri), tanz, entschiedenVon);
    if (const auto hinweise = tanzWeglassenHinweise(t, ri, tanz, regeln); !hinweise.empty())
        text += satz(". Abweichung: %1", verbinde(hinweise, " "));
    vermerke(t, jetzt, "Chairperson", text);
}

// Warum sich an den Tänzen der Runde nichts ändern lässt; leer, wenn es geht.
static std::string tanzWeglassenHindernis(const Turnier &t, int ri, const std::string &tanz, const std::string &entschiedenVon)
{
    if (!tanzWeglassenMoeglich(t, ri))
        return satz("Einen Tanz weglassen geht nur bei WDSF-Turnieren mit fünf Tänzen, in einer Vor- oder Zwischenrunde.");
    if (!tanz.empty() && std::find(t.taenze.begin(), t.taenze.end(), tanz) == t.taenze.end())
        return satz("%1 gehört nicht zu den Tänzen des Turniers.", tanz);
    if (!tanz.empty() && entschiedenVon.empty())
        return satz("Es fehlt, wer entschieden hat, dass der Tanz wegfällt.");
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    // Wer vor der Runde ausfällt (abTanz 0), stört nicht: Bei ihm zählt keine Stelle eines Tanzes.
    if (!r.beendet.empty() || erfassteWertungen(r) > 0 || !r.ajs.abzuege.empty() || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty()
        || !r.lifts.empty() || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [](const Rundenausfall &a) { return a.abTanz > 0; }))
        return satz("Ein Tanz lässt sich nur weglassen, bevor in der Runde etwas erfasst ist.");
    return {};
}

// Alle Tänze des Turniers außer `tanz`. Eine geänderte Reihenfolge bleibt: Was wieder dazukommt, steht vor dem Tanz, der im
// Turnier darauf folgt.
static std::vector<std::string> tanzfolgeOhne(const Turnier &t, std::vector<std::string> folge, const std::string &tanz)
{
    for (std::size_t i = t.taenze.size(); i-- > 0;)
        if (std::find(folge.begin(), folge.end(), t.taenze[i]) == folge.end())
            folge.insert(i + 1 < t.taenze.size() ? std::find(folge.begin(), folge.end(), t.taenze[i + 1]) : folge.end(), t.taenze[i]);
    std::erase(folge, tanz);
    return folge;
}

// Auslosung nach neuer Tanzfolge; `stelle`: je neuem Tanz seine bisherige Stelle, -1 = kommt dazu.
static Auslosung umgestellteAuslosung(const Rundenauslosung &los, const std::vector<int> &stelle)
{
    Auslosung gruppen;
    for (std::size_t i = 0; i < stelle.size(); ++i) {
        const int s = stelle[i];
        gruppen.push_back(los.gruppen[static_cast<std::size_t>(std::max(s, 0))]); // nicht je Tanz gelost: alle gleich
        if (s >= 0 || !los.jeTanz)
            continue;
        // Je Tanz gelost: nur der zurückkehrende Tanz bekommt neue Gruppen, die übrigen bleiben (und ihre Ausdrucke).
        std::vector<int> nummern;
        for (const auto &g : gruppen.back())
            nummern.insert(nummern.end(), g.begin(), g.end());
        std::sort(nummern.begin(), nummern.end());
        const auto saat = static_cast<std::uint64_t>(los.startwert) * 31 + i + 1;
        gruppen.back() = loseGruppen(nummern, 1, static_cast<int>(gruppen.back().size()), saat, true).front();
    }
    return gruppen;
}

static void stelleAuslosungUm(Runde &r, const std::vector<int> &stelle, std::size_t vorher)
{
    if (!hatAuslosung(r) || r.auslosung.gruppen.size() != vorher) {
        r.auslosung = {};
        for (Rundenausfall &a : r.ausfaelle)
            a.gruppen.clear();
        return;
    }
    r.auslosung.gruppen = umgestellteAuslosung(r.auslosung, stelle);
    for (Rundenausfall &a : r.ausfaelle)
        if (a.gruppen.size() == vorher) {
            std::vector<int> g;
            for (int s : stelle)
                g.push_back(a.gruppen[static_cast<std::size_t>(std::max(s, 0))]);
            a.gruppen = std::move(g);
        }
}

static void stelleTanzfolgeUm(Runde &r, const std::vector<std::string> &alt, const std::vector<std::string> &neu)
{
    std::vector<int> stelle; // je neuem Tanz seine bisherige Stelle, -1 = kommt dazu
    for (const std::string &x : neu) {
        const auto it = std::find(alt.begin(), alt.end(), x);
        stelle.push_back(it == alt.end() ? -1 : static_cast<int>(it - alt.begin()));
    }
    stelleAuslosungUm(r, stelle, alt.size());
    if (r.ajs.tanzarten.size() == alt.size()) {
        std::vector<AjsTanzart> arten;
        for (int s : stelle)
            arten.push_back(s < 0 ? AjsTanzart::Gruppe : r.ajs.tanzarten[static_cast<std::size_t>(s)]);
        r.ajs.tanzarten = std::move(arten);
    }
}

std::string lasseTanzWeg(Turnier &t, int ri, const std::string &tanz, const std::string &entschiedenVon)
{
    if (const std::string hindernis = tanzWeglassenHindernis(t, ri, tanz, entschiedenVon); !hindernis.empty())
        return hindernis;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<std::string> alt = effektiveTaenze(t, r), neu = tanzfolgeOhne(t, alt, tanz);
    if (neu != alt) {
        stelleTanzfolgeUm(r, alt, neu);
        r.taenze = neu == t.taenze ? std::vector<std::string>{} : neu;
        r.wertungen.clear(); // leer, nur die Form ändert sich
        normalisiere(t);
    }
    r.tanzwahlVon = tanz.empty() ? std::string() : entschiedenVon;
    return {};
}

static bool etwasErfasst(const Runde &r, std::size_t i)
{
    if (i < r.kreuzsummen.size() && r.kreuzsummen[i] >= 0)
        return true;
    if (i < r.startnummern.size()) {
        const int nr = r.startnummern[i];
        if (std::any_of(r.lifts.begin(), r.lifts.end(), [nr](const Liftwertung &l) { return l.startnummer == nr; })
            || std::any_of(r.zettelsummen.begin(), r.zettelsummen.end(), [nr](const Zettelsumme &z) { return z.startnummer == nr; })
            || std::any_of(r.trickvermerke.begin(), r.trickvermerke.end(), [nr](const Trickvermerk &x) { return x.startnummer == nr; })
            || std::any_of(r.ajs.wertungen.begin(), r.ajs.wertungen.end(), [nr](const AjsEintrag &e) { return e.startnummer == nr; }))
            return true;
    }
    return std::any_of(r.wertungen.begin(), r.wertungen.end(), [i](const auto &tanz) {
        return i < tanz.size() && std::any_of(tanz[i].begin(), tanz[i].end(), [](int w) { return w != 0; });
    });
}

static void entferneAusRunde(Runde &r, std::size_t i)
{
    r.startnummern.erase(r.startnummern.begin() + static_cast<std::ptrdiff_t>(i));
    for (auto &tanz : r.wertungen)
        if (i < tanz.size())
            tanz.erase(tanz.begin() + static_cast<std::ptrdiff_t>(i));
    if (i < r.kreuzsummen.size())
        r.kreuzsummen.erase(r.kreuzsummen.begin() + static_cast<std::ptrdiff_t>(i));
}

// Warum sich ein Nachrücken nicht zurücknehmen lässt, und was vorher zu tun ist.
static std::string nachrueckerHindernis(const Runde &r, std::size_t i)
{
    const int nr = r.startnummern[i];
    const auto a = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
    if (a != r.ausfaelle.end())
        return a->art == Ausfallart::Disqualifikation
                   ? satz("Nr. %1 (nachgerückt) ist in dieser Runde disqualifiziert. Erst diese Disqualifikation zurücknehmen.", nr)
               : a->abTanz > 0
                   ? satz("Nr. %1 (nachgerückt) ist in dieser Runde ausgefallen. Erst in der Wertung den Ausfall von Nr. %1 zurücknehmen.", nr)
                   : satz("Nr. %1 (nachgerückt) ist selbst ausgefallen. Erst den Rückzug von Nr. %1 zurücknehmen.", nr);
    return satz("Für Nr. %1 (nachgerückt) ist in dieser Runde schon etwas erfasst. Erst die Eingaben zu Nr. %1 löschen.", nr);
}

std::string nimmNachrueckenZurueck(Turnier &t, int ri, int startnummer, bool nurPruefen)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return satz("Runde fehlt");
    Runde &r = t.runden[static_cast<size_t>(ri)];
    const auto n = std::find_if(r.nachgerueckt.begin(), r.nachgerueckt.end(), [startnummer](const Nachruecker &x) { return x.startnummer == startnummer && x.fuer == 0; });
    const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), startnummer) - r.startnummern.begin());
    if (n == r.nachgerueckt.end() || i >= r.startnummern.size())
        return satz("Startnummer fehlt");
    if (etwasErfasst(r, i) || std::any_of(r.nachgerueckt.begin(), r.nachgerueckt.end(), [startnummer](const Nachruecker &x) { return x.fuer == startnummer; }))
        return nachrueckerHindernis(r, i);
    if (nurPruefen)
        return {};
    r.nachgerueckt.erase(n);
    std::erase_if(r.ausfaelle, [startnummer](const Rundenausfall &x) { return x.startnummer == startnummer; });
    entferneAusRunde(r, i);
    Rundenauslosung los = std::move(r.auslosung);
    for (auto &tanz : los.gruppen) {
        for (auto &g : tanz)
            std::erase(g, startnummer);
        std::erase_if(tanz, [](const auto &g) { return g.empty(); });
    }
    if (r.bezeichnung.empty()) // wie in rueckeNach
        gibPhaseFrei(r);
    normalisiere(t);
    t.runden[static_cast<size_t>(ri)].auslosung = std::move(los);
    return {};
}

// Der Zurückgekehrte kommt wieder in seine bisherigen `gruppen`.
static void nimmInAuslosungAuf(Turnier &t, int ri, int startnummer, const std::vector<int> &gruppen)
{
    Runde &r = t.runden[static_cast<size_t>(ri)];
    for (std::size_t d = 0; d < r.auslosung.gruppen.size() && d < gruppen.size(); ++d)
        if (const int g = gruppen[d]; g >= 0 && g < static_cast<int>(r.auslosung.gruppen[d].size()))
            r.auslosung.gruppen[d][static_cast<std::size_t>(g)].push_back(startnummer);
    sortiereGruppen(r.auslosung.gruppen);
    // Inzwischen neu gelost: in die kleinste Gruppe, die übrigen bleiben stehen.
    const std::vector<int> dabei = antretendePaare(r);
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    if (!r.einzelvortrag && !pruefeAuslosung(r.auslosung.gruppen, r.startnummern, taenze).empty())
        passeRundenauslosungAn(t, r, dabei);
    if (r.folgeNachNummer) // nach Startnummern gibt es nichts zu bewahren
        loseStartfolge(t, ri, 0, {});
}

std::string nimmRueckzugZurueck(Turnier &t, int ri, int startnummer, bool nurPruefen)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return satz("Runde fehlt");
    Runde &r = t.runden[static_cast<size_t>(ri)];
    const auto a = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [startnummer](const Rundenausfall &x) { return x.startnummer == startnummer; });
    if (a == r.ausfaelle.end())
        return satz("Startnummer fehlt");
    const auto n = std::find_if(r.nachgerueckt.begin(), r.nachgerueckt.end(), [startnummer](const Nachruecker &x) { return x.fuer == startnummer; });
    const int ersatz = n == r.nachgerueckt.end() ? 0 : n->startnummer;
    const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), ersatz) - r.startnummern.begin());
    const bool nachgerueckt = ersatz > 0 && i < r.startnummern.size();
    if (nachgerueckt
        && (etwasErfasst(r, i) || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &x) { return x.startnummer == ersatz; })))
        return nachrueckerHindernis(r, i);
    if (nurPruefen)
        return {};
    const std::vector<int> gruppen = a->gruppen;
    const bool vorRunde = a->abTanz <= 0;
    r.ausfaelle.erase(a);
    if (nachgerueckt) {
        r.nachgerueckt.erase(n);
        for (auto &tanz : r.auslosung.gruppen)
            for (auto &g : tanz)
                std::replace(g.begin(), g.end(), ersatz, startnummer);
        entferneAusRunde(r, i);
    }
    if (vorRunde && hatAuslosung(r))
        nimmInAuslosungAuf(t, ri, startnummer, gruppen);
    normalisiere(t);
    return {};
}

// Nimmt `id` samt seinen Wertungen aus der Runde und merkt sie in `g`; `ids` ist das bisherige Gericht der Runde.
static void streicheWertungen(Runde &r, std::vector<int> ids, int id, Gerichtswechsel::Gestrichen &g)
{
    const auto it = std::find(ids.begin(), ids.end(), id);
    const auto w = it - ids.begin();
    ids.erase(it);
    g.startnummern = r.startnummern;
    for (auto &tanz : r.wertungen) {
        std::vector<int> spalte;
        for (auto &zeile : tanz) {
            const bool da = w < static_cast<std::ptrdiff_t>(zeile.size());
            spalte.push_back(da ? zeile[static_cast<std::size_t>(w)] : 0);
            if (da)
                zeile.erase(zeile.begin() + w);
        }
        g.werte.push_back(std::move(spalte));
    }
    if (r.eingabeart == Eingabeart::Kreuzsumme) { // seine Kreuze stecken in jeder Summe
        g.kreuzsummen = r.kreuzsummen;
        std::fill(r.kreuzsummen.begin(), r.kreuzsummen.end(), -1);
    }
    g.erfasst = std::erase(r.erfassteZettel, id) > 0;
    std::erase_if(r.lifts, [&](const Liftwertung &l) {
        if (l.wertungsrichterId != id)
            return false;
        g.liftTanz.push_back(l.tanz);
        g.liftPaar.push_back(l.startnummer);
        return true;
    });
    for (std::size_t k = 0; k < r.wrGruppen.size(); ++k)
        if (std::erase(r.wrGruppen[k].wertungsrichterIds, id) > 0)
            g.wrGruppen.push_back(static_cast<int>(k));
    r.wertungsrichterIds = std::move(ids);
}

bool streicheAusLaufenderRunde(Turnier &t, int ri, int id)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    Runde &r = t.runden[static_cast<size_t>(ri)];
    std::vector<int> ids = effektiveWertungsrichter(t, r);
    if (std::find(ids.begin(), ids.end(), id) == ids.end())
        return false;
    Gerichtswechsel::Gestrichen g;
    g.runde = ri;
    g.wertungsrichterIds = ids;
    if (istAjsRunde(r)) {
        // Die Gruppen bleiben, wie sie sind; gerechnet wird mit den übrigen der Gruppe (Entscheidung AJS-A5).
        g.ajs = true;
        setzeAjsAusgefallen(r.ajs, id, true);
        r.wertungsrichterIds = std::move(ids);
    } else {
        if (ids.size() <= static_cast<std::size_t>(kMindestWertungsrichter))
            return false;
        streicheWertungen(r, std::move(ids), id, g);
    }
    auto &l = t.ablauf.gerichtswechsel;
    if (const auto x = std::find_if(l.rbegin(), l.rend(), [id](const Gerichtswechsel &e) { return e.altId == id; }); x != l.rend())
        x->gestrichen = std::move(g);
    normalisiere(t);
    return true;
}

// Das Gericht der Runde mit `id` an seiner Stelle. Nur er kommt dazu: Wer vor oder nach ihm gestrichen wurde, folgt seiner
// eigenen Rücknahme.
static std::vector<int> gerichtMit(const Turnier &t, std::vector<int> gericht, const Gerichtswechsel::Gestrichen &g, int id)
{
    const auto stelle = [](const std::vector<int> &l, int wr) { return std::find(l.begin(), l.end(), wr) - l.begin(); };
    const std::vector<int> &folge = std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), id) != t.wertungsrichterIds.end()
                                        ? t.wertungsrichterIds : g.wertungsrichterIds;
    if (std::find(gericht.begin(), gericht.end(), id) == gericht.end())
        gericht.insert(std::find_if(gericht.begin(), gericht.end(), [&](int wr) {
            const auto p = stelle(folge, wr);
            return p < static_cast<std::ptrdiff_t>(folge.size()) && p > stelle(folge, id);
        }), id);
    return gericht;
}

// Nach Kennung, nicht nach Stelle: Jeder behält seine eigenen Wertungen, gleich wie viele inzwischen wechselten.
static void setzeWertungenWiederEin(Runde &r, const Gerichtswechsel::Gestrichen &g, const std::vector<int> &jetzige,
                                    const std::vector<int> &gericht, int id)
{
    for (std::size_t d = 0; d < r.wertungen.size(); ++d)
        for (std::size_t s = 0; s < r.wertungen[d].size() && s < r.startnummern.size(); ++s) {
            const auto paar = static_cast<std::size_t>(std::find(g.startnummern.begin(), g.startnummern.end(), r.startnummern[s]) - g.startnummern.begin());
            const std::vector<int> alt = r.wertungen[d][s];
            std::vector<int> neu;
            for (const int wr : gericht) {
                const auto k = static_cast<std::size_t>(std::find(jetzige.begin(), jetzige.end(), wr) - jetzige.begin());
                neu.push_back(wr == id ? (d < g.werte.size() && paar < g.werte[d].size() ? g.werte[d][paar] : 0) : k < alt.size() ? alt[k] : 0);
            }
            r.wertungen[d][s] = std::move(neu);
        }
}

static void nimmInWrGruppenAuf(Runde &r, const Gerichtswechsel::Gestrichen &g, int id)
{
    for (int k : g.wrGruppen)
        if (k >= 0 && k < static_cast<int>(r.wrGruppen.size()))
            if (auto &ids = r.wrGruppen[static_cast<std::size_t>(k)].wertungsrichterIds; std::find(ids.begin(), ids.end(), id) == ids.end())
                ids.push_back(id);
    // Nach seinem Ausfall neu gelost: in die kleinste Gruppe.
    if (g.wrGruppen.empty() && !r.wrGruppen.empty() && !wrGruppe(r, id)
        && std::none_of(r.wrGruppen.begin(), r.wrGruppen.end(), [](const Wrgruppe &x) { return x.wertungsrichterIds.empty(); }))
        std::min_element(r.wrGruppen.begin(), r.wrGruppen.end(), [](const Wrgruppe &a, const Wrgruppe &b) {
            return a.wertungsrichterIds.size() < b.wertungsrichterIds.size();
        })->wertungsrichterIds.push_back(id);
}

// Gegenstück zu streicheAusLaufenderRunde: Was die übrigen inzwischen abgegeben haben, bleibt.
void ablauf_intern::stelleGestrichenesWiederHer(Turnier &t, const Gerichtswechsel::Gestrichen &g, int id)
{
    if (g.runde < 0 || g.runde >= static_cast<int>(t.runden.size()))
        return;
    Runde &r = t.runden[static_cast<std::size_t>(g.runde)];
    if (g.ajs) {
        if (istAjsRunde(r)) {
            setzeAjsAusgefallen(r.ajs, id, false);
        } else if (!rundeGewertet(r)) { // inzwischen auf Kreuze umgestellt: wieder das ganze Gericht des Turniers
            r.wertungsrichterIds.clear();
            r.wertungen.clear();
            normalisiere(t);
        }
        return;
    }
    const std::vector<int> jetzige = effektiveWertungsrichter(t, r), gericht = gerichtMit(t, jetzige, g, id);
    setzeWertungenWiederEin(r, g, jetzige, gericht, id);
    r.wertungsrichterIds = gericht;
    // Kreuzsummen gehören zum ganzen Gericht: Die alten gelten nur, wenn wieder dieselben werten, sonst neu eingeben.
    if (g.kreuzsummen.size() == r.kreuzsummen.size() && !g.kreuzsummen.empty()) {
        if (std::is_permutation(gericht.begin(), gericht.end(), g.wertungsrichterIds.begin(), g.wertungsrichterIds.end()))
            r.kreuzsummen = g.kreuzsummen;
        else
            std::fill(r.kreuzsummen.begin(), r.kreuzsummen.end(), -1);
    }
    if (g.erfasst && std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) == r.erfassteZettel.end())
        r.erfassteZettel.push_back(id);
    for (std::size_t i = 0; i < g.liftTanz.size() && i < g.liftPaar.size(); ++i)
        r.lifts.push_back({g.liftPaar[i], g.liftTanz[i], id});
    nimmInWrGruppenAuf(r, g, id);
    normalisiere(t);
}

} // namespace tz

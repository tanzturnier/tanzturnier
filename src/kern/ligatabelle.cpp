#include "kern/ligatabelle.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>
#include <set>

namespace tz {

// Zum Vergleichen: klein, ohne Leerzeichen; Umlaute (UTF-8, U+00C0–U+00DE) ebenso.
std::string vergleichsform(const std::string &s)
{
    std::string r;
    for (std::size_t i = 0; i < s.size(); ++i) {
        auto c = static_cast<unsigned char>(s[i]);
        if (c == ' ' || c == '\t')
            continue;
        if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0) { // geschütztes Leerzeichen
            ++i;
            continue;
        }
        if (c >= 'A' && c <= 'Z')
            c = static_cast<unsigned char>(c + 32);
        else if (c >= 0x80 && c <= 0x9E && !r.empty() && static_cast<unsigned char>(r.back()) == 0xC3)
            c = static_cast<unsigned char>(c + 32);
        r += static_cast<char>(c);
    }
    return r;
}

namespace {

std::optional<Ligaregeln> ausRegelwerk(const Turnier &t, const Regelwerk &r)
{
    if (r.fehlt || r.ablaeufe.implizit || r.ablaeufe.ablaeufe.empty())
        return std::nullopt;
    const Ablaufbezug b = ablaufDesTurniers(t, r, false);
    if (b.implizit || !b.ablauf || !b.ablauf->platzziffern.vorhanden || !b.ablauf->rangliste.vorhanden)
        return std::nullopt;
    const Ranglistenregel &l = b.ablauf->rangliste;
    return Ligaregeln{l.turniereVon, l.turniereBis, b.ablauf->platzziffern.nichtAngetretenZuschlag,
                      l.abstiegAbNichtAntritten, l.abstiegFundstelle, l.fundstellen,
                      r.anzeigename.empty() ? r.fassung : r.anzeigename};
}

bool steht(const std::vector<int> &l, int x) { return std::find(l.begin(), l.end(), x) != l.end(); }

// Wertungen für Regel 11 (I 23.1.3): Plätze der Endrunde, sonst die Kreuze der letzten
// Auswahlrunde (die beste, die erreicht wurde), in Plätze umgerechnet.
// `nur`: im kombinierten Turnier die Starter der eigenen Startgruppe; Plätze und Kreuze zählen
// dann nur unter ihnen (I 12.1, Annahme L-A7). Leer = alle.
void setzeWertungen(Ligateilnehmer &x, const Turnier &t, const std::vector<int> &nur)
{
    const auto dabei = [&nur](int nr) { return nur.empty() || steht(nur, nr); };
    for (std::size_t i = t.runden.size(); i-- > 0;) {
        const Runde &r = t.runden[i];
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), x.startnummer);
        if (it == r.startnummern.end() || istAjsRunde(r))
            continue;
        const auto s = static_cast<std::size_t>(it - r.startnummern.begin());
        if (phasentypDerRunde(r) == Phasentyp::Platzierung) {
            if (!r.plaetze.anschliessendAn.empty() || r.plaetze.ab > 1) { // Platzierungsrunde: L-A3
                x.platzierungsrunde = true;
                continue;
            }
            const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
            if (!e.auswertbar)
                return;
            for (const TanzWertungen &tanz : e.wertungen)
                for (std::size_t w = 0; w < tanz[s].size(); ++w) {
                    int platz = tanz[s][w];
                    if (!nur.empty() && platz > 0) { // unter den eigenen neu gezählt
                        const int gemeinsam = platz;
                        platz = 1;
                        for (std::size_t i = 0; i < tanz.size() && i < r.startnummern.size(); ++i)
                            platz += dabei(r.startnummern[i]) && w < tanz[i].size() && tanz[i][w] > 0 && tanz[i][w] < gemeinsam;
                    }
                    x.wertungen.push_back(platz);
                }
            x.wertung = Ligawertung::Finale;
            return;
        }
        const int kreuz = r.zuQualifizieren;
        int starter = 0; // wer in der Runde angetreten ist
        for (int nr : r.startnummern)
            starter += dabei(nr) && std::none_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) {
                return a.startnummer == nr && a.abTanz == 0 && a.art == Ausfallart::NichtAngetreten;
            });
        if (kreuz <= 0)
            return;
        const std::size_t taenze = r.taenze.empty() ? t.taenze.size() : r.taenze.size();
        const std::size_t felder = taenze * effektiveWertungsrichter(t, r).size();
        if (r.eingabeart == Eingabeart::Kreuzsumme) {
            if (!nur.empty())
                return; // wie viele Kreuze an die eigene Startgruppe gingen, sagt die Summe nicht
            const int summe = s < r.kreuzsummen.size() ? r.kreuzsummen[s] : -1;
            if (summe < 0 || static_cast<std::size_t>(summe) > felder)
                return;
            x.wertungen.assign(static_cast<std::size_t>(summe), kreuz); // welcher Wertungsrichter, ist für Regel 11 gleich
            x.wertungen.resize(felder, starter);
        } else {
            if (r.wertungen.size() < taenze)
                return;
            for (std::size_t d = 0; d < taenze; ++d) {
                if (s >= r.wertungen[d].size())
                    return;
                const bool ausfall = feldDurchAusfall(r, static_cast<int>(d), static_cast<int>(s));
                for (std::size_t w = 0; w < r.wertungen[d][s].size(); ++w) {
                    int vergeben = kreuz;
                    if (!nur.empty()) {
                        vergeben = 0;
                        for (std::size_t i = 0; i < r.wertungen[d].size() && i < r.startnummern.size(); ++i)
                            vergeben += dabei(r.startnummern[i]) && w < r.wertungen[d][i].size() && r.wertungen[d][i][w] > 0;
                    }
                    x.wertungen.push_back(r.wertungen[d][s][w] > 0 && !ausfall ? vergeben : starter);
                }
            }
        }
        x.wertung = Ligawertung::Kreuze;
        return;
    }
}

bool gleicheFormation(const Ligaformation &f, const Ligateilnehmer &x)
{
    if (!f.teamId.empty() && !x.teamId.empty())
        return f.teamId == x.teamId;
    return vergleichsform(f.name) == vergleichsform(x.name) && vergleichsform(f.verein) == vergleichsform(x.verein);
}

bool belegt(const Ligaturnier &t, int formationId)
{
    return std::any_of(t.teilnehmer.begin(), t.teilnehmer.end(),
                       [&](const Ligateilnehmer &x) { return x.formationId == formationId; });
}

int naechsteId(const Ligazusammenstellung &z)
{
    int id = 0;
    for (const Ligaformation &f : z.formationen)
        id = std::max(id, f.id);
    return id + 1;
}

void raeumeAuf(Ligazusammenstellung &z)
{
    std::erase_if(z.formationen, [&](const Ligaformation &f) {
        return !f.vonHand && std::none_of(z.turniere.begin(), z.turniere.end(),
                                          [&](const Ligaturnier &t) { return belegt(t, f.id); });
    });
}

void sortiere(Ligazusammenstellung &z)
{
    std::stable_sort(z.turniere.begin(), z.turniere.end(), [](const Ligaturnier &a, const Ligaturnier &b) {
        if (a.datum.empty() != b.datum.empty())
            return b.datum.empty(); // ohne Datum ans Ende
        return a.datum < b.datum;
    });
}

// Schlechteste Platzziffer mit Zuschlag (I 22.3). Eingelesene Turniere bringen sie bei den nicht
// Angetretenen mit; fehlt dort nur die Meldung, folgt sie wie im Handturnier aus den übrigen. 0 = keine da.
int nichtAngetretenZehntel(const Ligaturnier &t, const Ligaregeln &r)
{
    int schlechteste = 0;
    for (const Ligateilnehmer &x : t.teilnehmer)
        if (x.status != Ligastatus::Offen && x.status != Ligastatus::NichtAngetreten)
            schlechteste = std::max(schlechteste, x.zehntel);
    return schlechteste ? schlechteste + 10 * r.nichtAngetretenZuschlag : 0;
}

std::string aufzaehlung(const std::vector<std::string> &l)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : ", ") + x;
    return s;
}

// Getanzt wird im führenden Turnier; `nur` sind dort die Starter des Turniers `t` (leer = nicht kombiniert).
struct Ligaquelle {
    const Turnier *getanzt = nullptr;
    std::vector<int> nur;
};

Ligaquelle ligaquelle(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    Ligaquelle q{f ? f : &t, {}};
    if (istKombiniert(v, t))
        for (const Meldung &m : q.getanzt->meldungen)
            if (ursprungDerMeldung(*q.getanzt, m) == t.id)
                q.nur.push_back(m.startnummer);
    return q;
}

std::vector<Platzziffer> ligaplatzziffern(const Veranstaltung &v, const Turnier &t, const Ligaquelle &q)
{
    if (istKombiniert(v, t) && q.nur.empty())
        return {}; // niemand aus diesem Turnier gemeldet
    return platzziffern(*q.getanzt, regelnDesTurniers(v, *q.getanzt), q.nur);
}

} // namespace

// --- Einlesen ------------------------------------------------------------------------

std::optional<Ligaregeln> ligaregelnImTurnier(const Veranstaltung &v, const Turnier &t)
{
    const TurnierRegelwerk tr = regelwerkDesTurniers(v, t);
    if (tr.verband != Verband::DTV)
        return std::nullopt;
    const Regelwerk &eigene = regelnDesTurniers(v, t);
    if (auto r = ausRegelwerk(t, eigene))
        return r;
    // Die Platzziffern des Turniers müssen nach seinen eigenen Regeln feststehen.
    const Regelwerk *neu = findeRegelwerk(tr.verband, tr.fassung);
    return neu && !eigene.eigen() ? ausRegelwerk(t, *neu) : std::nullopt;
}

std::optional<Ligaregeln> ligaregelnJmc(const std::string &datum)
{
    Turnier t;
    t.wettbewerbsart = "FormationJMC";
    t.turnierart = "JMC";
    t.turnierform = "LT";
    const Regelwerk *r = findeRegelwerk(Verband::DTV, fassungFuerDatum(Verband::DTV, datum));
    return r ? ausRegelwerk(t, *r) : std::nullopt;
}

std::string ligaturnierHindernis(const Veranstaltung &v, const Turnier &t)
{
    if (ligaplatzziffern(v, t, ligaquelle(v, t)).empty())
        return satz("Das Ergebnis steht noch nicht fest.");
    return {};
}

Ligaturnier leseLigaturnier(const Veranstaltung &v, const Turnier &t, const std::string &datei)
{
    Ligaturnier l;
    l.titel = t.titel;
    l.datum = t.datum.substr(0, 10);
    l.ort = v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort;
    l.startgruppe = t.startgruppe;
    l.liga = t.startklasse;
    l.turnierNummer = t.turnierNummer;
    l.regelwerk = regelwerkDesTurniers(v, t).name;
    l.datei = datei;
    l.turnierId = t.id;
    const Ligaquelle quelle = ligaquelle(v, t);
    const std::vector<Platzziffer> pz = ligaplatzziffern(v, t, quelle);
    const std::optional<Ligaregeln> regeln = ligaregelnImTurnier(v, t);
    const int zuschlag = regeln ? regeln->nichtAngetretenZuschlag : 0;
    for (const Platzziffer &p : pz)
        l.gestartet += p.art != Platzzifferart::NichtAngetreten;
    std::size_t felder = 0;
    for (const Platzziffer &p : pz) {
        Ligateilnehmer x;
        x.startnummer = p.startnummer;
        x.zehntel = p.zehntel;
        for (const Meldung &m : quelle.getanzt->meldungen)
            if (m.startnummer == p.startnummer && m.status != Meldestatus::Abgemeldet)
                if (const Starter *s = findeStarter(v, m.starterId)) {
                    x.name = anzeigename(*s);
                    x.verein = s->verein.name;
                    x.teamId = s->paarId;
                }
        switch (p.art) {
        case Platzzifferart::Ertanzt: x.status = Ligastatus::Ertanzt; break;
        case Platzzifferart::Abbruch: x.status = Ligastatus::Abbruch; break;
        case Platzzifferart::Disqualifiziert: x.status = Ligastatus::Disqualifiziert; break;
        case Platzzifferart::NichtAngetreten: x.status = Ligastatus::NichtAngetreten; break;
        }
        if (x.status == Ligastatus::Ertanzt || x.status == Ligastatus::Abbruch) {
            setzeWertungen(x, *quelle.getanzt, quelle.nur);
            felder = std::max(felder, x.wertungen.size());
        }
        l.teilnehmer.push_back(std::move(x));
    }
    for (Ligateilnehmer &x : l.teilnehmer)
        if (x.status == Ligastatus::Disqualifiziert || x.status == Ligastatus::NichtAngetreten) { // L-A5
            x.wertungen.assign(felder, l.gestartet + (x.status == Ligastatus::NichtAngetreten ? zuschlag : 0));
            x.wertung = Ligawertung::LetzterPlatz;
        }
    return l;
}

// --- Bearbeiten -----------------------------------------------------------------------

const Ligaformation *findeLigaformation(const Ligazusammenstellung &z, int id)
{
    for (const Ligaformation &f : z.formationen)
        if (f.id == id)
            return &f;
    return nullptr;
}

std::string ligaturnierName(const Ligaturnier &t)
{
    return !t.ort.empty() ? t.ort : !t.titel.empty() ? t.titel : t.datum;
}

void ordneFormationenZu(Ligazusammenstellung &z)
{
    for (Ligaturnier &t : z.turniere)
        for (Ligateilnehmer &x : t.teilnehmer) {
            if (x.formationId || x.vonHand)
                continue;
            // Gleiche ID geht vor gleichem Namen.
            Ligaformation *treffer = nullptr;
            for (Ligaformation &f : z.formationen)
                if (gleicheFormation(f, x) && !belegt(t, f.id)
                    && (!treffer || (treffer->teamId.empty() && !f.teamId.empty() && !x.teamId.empty())))
                    treffer = &f;
            if (treffer) {
                if (treffer->teamId.empty())
                    treffer->teamId = x.teamId;
                x.formationId = treffer->id;
            } else {
                z.formationen.push_back({naechsteId(z), x.name, x.verein, x.teamId});
                x.formationId = z.formationen.back().id;
            }
        }
}

std::string fuegeLigaturnierHinzu(Ligazusammenstellung &z, Ligaturnier t)
{
    for (const Ligaturnier &x : z.turniere)
        if (!t.vonHand() && ((x.datei == t.datei && x.turnierId == t.turnierId)
                             || (!t.turnierNummer.empty() && x.turnierNummer == t.turnierNummer)))
            return satz("%1 steht schon in der Zusammenstellung.", ligaturnierName(t));
    z.turniere.push_back(std::move(t));
    sortiere(z);
    ordneFormationenZu(z);
    return {};
}

void aktualisiereLigaturnier(Ligazusammenstellung &z, std::size_t turnier, Ligaturnier neu)
{
    if (turnier >= z.turniere.size())
        return;
    const Ligaturnier alt = z.turniere[turnier];
    for (Ligateilnehmer &x : neu.teilnehmer)
        for (const Ligateilnehmer &a : alt.teilnehmer)
            if (!a.teamId.empty() && !x.teamId.empty() ? a.teamId == x.teamId : a.startnummer == x.startnummer && a.name == x.name) {
                x.formationId = a.formationId;
                x.vonHand = a.vonHand;
            }
    z.turniere[turnier] = std::move(neu);
    sortiere(z);
    ordneFormationenZu(z);
    raeumeAuf(z);
}

void entferneLigaturnier(Ligazusammenstellung &z, std::size_t turnier)
{
    if (turnier >= z.turniere.size())
        return;
    z.turniere.erase(z.turniere.begin() + static_cast<std::ptrdiff_t>(turnier));
    raeumeAuf(z);
}

std::string setzeLigazuordnung(Ligazusammenstellung &z, std::size_t turnier, std::size_t teilnehmer, int formationId)
{
    Ligaturnier &t = z.turniere.at(turnier);
    Ligateilnehmer &x = t.teilnehmer.at(teilnehmer);
    if (formationId == x.formationId)
        return {};
    if (formationId == kNeueFormation) {
        z.formationen.push_back({naechsteId(z), x.name, x.verein, x.teamId});
        formationId = z.formationen.back().id;
    } else if (formationId != 0) {
        const Ligaformation *f = findeLigaformation(z, formationId);
        if (!f)
            return satz("Diese Formation gibt es nicht mehr.");
        if (belegt(t, formationId))
            return satz("%1 steht in diesem Turnier schon bei einem anderen Teilnehmer.", f->name);
    }
    x.formationId = formationId;
    x.vonHand = true;
    raeumeAuf(z);
    return {};
}

int neueLigaformation(Ligazusammenstellung &z, const std::string &name, const std::string &verein)
{
    z.formationen.push_back({naechsteId(z), name, verein, {}, true});
    return z.formationen.back().id;
}

std::string setzeLigaplatzziffer(Ligazusammenstellung &z, std::size_t turnier, int formationId, const std::string &text)
{
    Ligaturnier &t = z.turniere.at(turnier);
    const Ligaformation *f = findeLigaformation(z, formationId);
    if (!t.vonHand() || !f)
        return satz("Nur Turniere, die von Hand ergänzt sind, lassen sich ändern.");
    std::string s = vergleichsform(text);
    std::replace(s.begin(), s.end(), '.', ',');
    Ligastatus status = Ligastatus::Ertanzt;
    int zehntel = 0;
    if (s.empty()) {
        std::erase_if(t.teilnehmer, [&](const Ligateilnehmer &x) { return x.formationId == formationId; });
        return {};
    }
    if (s == "n") {
        status = Ligastatus::NichtAngetreten;
    } else {
        const std::size_t k = s.find(',');
        const std::string ganz = s.substr(0, k), rest = k == std::string::npos ? "0" : s.substr(k + 1);
        const bool zahl = !ganz.empty() && ganz.size() <= 3 && ganz.find_first_not_of("0123456789") == std::string::npos;
        // Ganze oder halbe Zahl: etwas anderes ergibt der Mittelwert benachbarter Plätze nie (I 22.2).
        if (!zahl || (rest != "0" && rest != "5") || std::stoi(ganz) < 1)
            return satz("Bitte eine Platzziffer wie 3 oder 3,5 eingeben, „n“ für nicht angetreten.");
        zehntel = 10 * std::stoi(ganz) + 5 * (rest == "5");
    }
    for (Ligateilnehmer &x : t.teilnehmer)
        if (x.formationId == formationId) {
            x.status = status;
            x.zehntel = zehntel;
            return {};
        }
    Ligateilnehmer x;
    x.name = f->name;
    x.verein = f->verein;
    x.teamId = f->teamId;
    x.formationId = formationId;
    x.vonHand = true;
    x.status = status;
    x.zehntel = zehntel;
    t.teilnehmer.push_back(std::move(x));
    return {};
}

// --- Auswerten ------------------------------------------------------------------------

std::string ligazellenText(const Ligazelle &c)
{
    switch (c.status) {
    case Ligastatus::Offen: return "–";
    case Ligastatus::Ertanzt: break;
    case Ligastatus::Abbruch: return platzzifferText(c.zehntel) + " A";
    case Ligastatus::Disqualifiziert: return platzzifferText(c.zehntel) + " D";
    case Ligastatus::NichtAngetreten: return platzzifferText(c.zehntel) + " n";
    }
    return platzzifferText(c.zehntel);
}

Ligatabelle werteLiga(const Ligazusammenstellung &z)
{
    Ligatabelle e;
    std::vector<const Ligaformation *> f;
    for (const Ligaformation &x : z.formationen)
        if (!x.ausserWertung)
            f.push_back(&x);
    const std::size_t n = f.size(), m = z.turniere.size();
    auto name = [&](int i) { return f[static_cast<std::size_t>(i)]->name; };

    // --- Hinweise zur Zusammenstellung
    if (m && z.regeln.turniereVon && static_cast<int>(m) < z.regeln.turniereVon)
        e.hinweise.push_back(satz("Vorläufig: %1 von mindestens %2 Ligaturnieren (%3).", m, z.regeln.turniereVon,
                                  aufzaehlung(z.regeln.fundstellen)));
    if (z.regeln.turniereBis && static_cast<int>(m) > z.regeln.turniereBis)
        e.hinweise.push_back(satz("%1 Ligaturniere, vorgesehen sind höchstens %2 (%3).", m, z.regeln.turniereBis,
                                  aufzaehlung(z.regeln.fundstellen)));
    std::set<std::string> ligen;
    for (const Ligaturnier &t : z.turniere)
        if (!t.vonHand())
            ligen.insert(t.startgruppe + (t.startgruppe.empty() || t.liga.empty() ? "" : " ") + t.liga);
    if (ligen.size() > 1)
        e.hinweise.push_back(satz("Die Turniere gehören nicht alle zu derselben Liga: %1.",
                                  aufzaehlung({ligen.begin(), ligen.end()})));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j)
            if (vergleichsform(f[i]->name) == vergleichsform(f[j]->name)
                && vergleichsform(f[i]->verein) == vergleichsform(f[j]->verein))
                e.hinweise.push_back(satz("%1 steht zweimal in der Tabelle. Bitte die Zuordnung prüfen.", f[i]->name));

    // --- Platzziffern
    std::vector<std::vector<double>> ziffern(m, std::vector<double>(n, 0));
    std::vector<std::vector<const Ligateilnehmer *>> teilnahme(m, std::vector<const Ligateilnehmer *>(n, nullptr));
    e.vollstaendig = n && m;
    for (std::size_t i = 0; i < n; ++i) {
        Ligazeile zeile;
        zeile.formationId = f[i]->id;
        int fehlt = 0;
        for (std::size_t t = 0; t < m; ++t) {
            const Ligaturnier &lt = z.turniere[t];
            Ligazelle c;
            for (const Ligateilnehmer &x : lt.teilnehmer)
                if (x.formationId == f[i]->id) {
                    teilnahme[t][i] = &x;
                    c.status = x.status;
                    c.zehntel = x.zehntel;
                }
            if (!teilnahme[t][i] && !lt.vonHand()) {
                c.status = Ligastatus::NichtAngetreten;
                c.nichtGemeldet = true;
                e.hinweise.push_back(satz("%1 ist in %2 nicht oder nicht mehr gemeldet und zählt dort als nicht angetreten.", f[i]->name,
                                          ligaturnierName(lt)));
            }
            if (c.status == Ligastatus::NichtAngetreten && (c.nichtGemeldet || lt.vonHand())) {
                c.zehntel = nichtAngetretenZehntel(lt, z.regeln);
                if (!c.zehntel)
                    c.status = Ligastatus::Offen;
            }
            if (c.status == Ligastatus::Offen) {
                e.vollstaendig = false;
                e.hinweise.push_back(satz("Die Platzziffer von %1 in %2 fehlt. Plätze gibt es erst, wenn alle da sind.",
                                          f[i]->name, ligaturnierName(lt)));
            }
            fehlt += c.status == Ligastatus::NichtAngetreten;
            zeile.summe += c.zehntel;
            ziffern[t][i] = c.zehntel / 10.0;
            zeile.zellen.push_back(c);
        }
        if (z.regeln.abstiegAbNichtAntritten && fehlt >= z.regeln.abstiegAbNichtAntritten)
            e.hinweise.push_back(satz("%1 ist zu %2 Ligaturnieren nicht angetreten: Abstieg nach %3 prüfen.", f[i]->name, fehlt,
                                      z.regeln.abstiegFundstelle));
        e.zeilen.push_back(std::move(zeile));
    }
    if (!e.vollstaendig) {
        const auto luecke = [](const Ligazeile &x) {
            return std::any_of(x.zellen.begin(), x.zellen.end(), [](const Ligazelle &c) { return c.status == Ligastatus::Offen; });
        };
        std::stable_sort(e.zeilen.begin(), e.zeilen.end(), [&](const Ligazeile &a, const Ligazeile &b) {
            return luecke(a) != luecke(b) ? luecke(b) : a.summe < b.summe;
        });
        return e;
    }

    // --- Wertungen für Regel 11: je Turnier so viele Spalten, wie das Turnier Wertungen je Formation hat.
    std::vector<TanzWertungen> wertungen(m, TanzWertungen(n));
    std::vector<std::vector<std::string>> luecken(n); // Turniere, in denen die Wertungen der Formation fehlen
    for (std::size_t t = 0; t < m; ++t) {
        const Ligaturnier &lt = z.turniere[t];
        std::size_t felder = 0;
        for (const Ligateilnehmer &x : lt.teilnehmer)
            felder = std::max(felder, x.wertungen.size());
        for (std::size_t i = 0; i < n; ++i) {
            std::vector<int> &w = wertungen[t][i];
            if (teilnahme[t][i])
                w = teilnahme[t][i]->wertungen;
            else if (!lt.vonHand())
                w.assign(felder, lt.gestartet + z.regeln.nichtAngetretenZuschlag); // nicht gemeldet, L-A5 und L-A6
            if (felder == 0 || w.size() != felder)
                luecken[i].push_back(ligaturnierName(lt));
            w.resize(felder, 0);
        }
    }
    // Wer kommt überhaupt zu Regel 11? Ohne Wertungen bleibt dort alles gleichauf.
    std::map<double, std::vector<int>> regel11;
    {
        const std::vector<Endplatz> ohne = werteSumme(ziffern, {});
        for (std::size_t i = 0; i < n; ++i)
            if (ohne[i].regel == 11 && ohne[i].geteilt)
                regel11[ohne[i].platz].push_back(static_cast<int>(i));
    }
    std::set<int> offen;
    bool kreuze = false, platzierungsrunde = false, letzterPlatz = false;
    for (const auto &[platz, gruppe] : regel11) {
        std::vector<std::string> wo;
        for (int i : gruppe)
            if (!luecken[static_cast<std::size_t>(i)].empty())
                wo.push_back(name(i) + " (" + aufzaehlung(luecken[static_cast<std::size_t>(i)]) + ")");
        if (!wo.empty()) {
            // Eine Lücke genügt: Mit einem Teil der Wertungen wäre die Reihenfolge erfunden.
            for (int i : gruppe) {
                offen.insert(i);
                for (auto &tanz : wertungen)
                    std::fill(tanz[static_cast<std::size_t>(i)].begin(), tanz[static_cast<std::size_t>(i)].end(), 0);
            }
            e.hinweise.push_back(satz("Regel 11 ist nicht rechenbar, die Reihenfolge bleibt offen. Einzelwertungen fehlen für %1.",
                                      aufzaehlung(wo)));
            continue;
        }
        for (int i : gruppe)
            for (std::size_t t = 0; t < m; ++t) {
                const Ligateilnehmer *x = teilnahme[t][static_cast<std::size_t>(i)];
                letzterPlatz = letzterPlatz || !x || x->wertung == Ligawertung::LetzterPlatz;
                kreuze = kreuze || (x && x->wertung == Ligawertung::Kreuze);
                platzierungsrunde = platzierungsrunde || (x && x->wertung == Ligawertung::Kreuze && x->platzierungsrunde);
            }
    }
    if (kreuze)
        e.hinweise.push_back(satz("Regel 11 mit Kreuzen (TSO I 23.1.3): Ein Kreuz zählt als Platz in Höhe der Kreuzvorgabe, "
                                  "kein Kreuz als letzter Platz der Runde."));
    if (platzierungsrunde)
        e.hinweise.push_back(satz("Regel 11: Für Formationen aus der Platzierungsrunde zählen die Kreuze der Vorrunde (Auslegung)."));
    if (letzterPlatz)
        e.hinweise.push_back(satz("Regel 11: Disqualifikation und Nichtantreten zählen bei jedem Wertungsrichter als letzter Platz, "
                                  "Nichtantreten mit Zuschlag (Auslegung)."));

    // --- Rangliste
    std::vector<Skatingschritt> schritte;
    const std::vector<Endplatz> plaetze = werteSumme(ziffern, wertungen, &schritte);
    std::vector<double> endplaetze;
    for (const Endplatz &p : plaetze)
        endplaetze.push_back(p.platz);
    const std::vector<Platzbereich> bereiche = plaetzeAusEndrunde(endplaetze);
    for (std::size_t i = 0; i < n; ++i) {
        Ligazeile &zeile = e.zeilen[i];
        zeile.platz = bereiche[i];
        zeile.regel = plaetze[i].regel;
        zeile.offen = offen.count(static_cast<int>(i)) > 0;
        const Skatingschritt *letzter = nullptr;
        for (const Skatingschritt &s : schritte)
            if (steht(s.starter, static_cast<int>(i)))
                letzter = &s;
        if (!letzter)
            continue;
        if (zeile.offen) {
            zeile.begruendung = satz("Gleiche Summe, auch nach Regel 10 gleich. Regel 11 nicht rechenbar: Einzelwertungen fehlen.");
        } else if (zeile.platz.geteilt()) {
            zeile.begruendung = satz("Gleiche Summe, auch nach Regel 11 gleich.");
        } else {
            const auto s = static_cast<std::size_t>(
                std::find(letzter->starter.begin(), letzter->starter.end(), static_cast<int>(i)) - letzter->starter.begin());
            const Skatingschritt::Spalte &sp = letzter->spalten.back();
            const std::string summe = platzzifferText(static_cast<int>(sp.summe[s] * 10 + 0.5));
            zeile.begruendung = letzter->regel == 10
                                    ? satz("Gleiche Summe, Regel 10: %1 × Platz %2 und besser, Summe %3", sp.anzahl[s], sp.platz, summe)
                                    : satz("Gleiche Summe, Regel 11: %1 Wertungen Platz %2 und besser, Summe %3", sp.anzahl[s],
                                           sp.platz, summe);
        }
    }
    // Rechenweg je Gleichstand; die Schritte stehen schon nach Rang geordnet.
    std::map<int, std::vector<int>> nachSumme;
    for (std::size_t i = 0; i < n; ++i)
        nachSumme[e.zeilen[i].summe].push_back(static_cast<int>(i));
    for (const auto &[summe, gruppe] : nachSumme) {
        if (gruppe.size() < 2)
            continue;
        Ligagleichstand g;
        std::vector<std::string> namen;
        for (int i : gruppe)
            namen.push_back(name(i));
        g.titel = satz("Gleiche Summe %1: %2", platzzifferText(summe), aufzaehlung(namen));
        for (const Skatingschritt &s : schritte) {
            if (!steht(gruppe, s.starter.front()))
                continue;
            for (const Skatingschritt::Spalte &sp : s.spalten) {
                std::vector<std::string> werte;
                for (std::size_t k = 0; k < s.starter.size(); ++k)
                    werte.push_back(name(s.starter[k]) + " " + std::to_string(sp.anzahl[k]) + " ("
                                    + platzzifferText(static_cast<int>(sp.summe[k] * 10 + 0.5)) + ")");
                g.schritte.push_back(satz("Regel %1, Rang %2, Platz %3 und besser: %4", s.regel, s.platz, sp.platz, aufzaehlung(werte)));
            }
            if (s.regel == 11 && s.sieger.size() > 1)
                g.schritte.push_back(offen.count(s.starter.front()) ? satz("Regel 11, Rang %1: Einzelwertungen fehlen, offen.", s.platz)
                                                                    : satz("Regel 11, Rang %1: gleich. Die TSO lässt die Entscheidung offen.", s.platz));
        }
        e.gleichstaende.push_back(std::move(g));
    }
    std::stable_sort(e.zeilen.begin(), e.zeilen.end(),
                     [](const Ligazeile &a, const Ligazeile &b) { return a.platz.von < b.platz.von; });
    return e;
}

} // namespace tz

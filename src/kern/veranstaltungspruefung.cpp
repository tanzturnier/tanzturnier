#include "kern/veranstaltungspruefung.h"

#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"
#include "kern/startgeld.h"
#include "kern/testmodus.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

namespace {

using Schwere = Befundschwere;
using Stelle = Pruefstelle;
using Bereich = Pruefbereich;

constexpr std::size_t kHoechstensGenannt = 8;

std::string tagVon(const std::string &datum) { return datum.substr(0, std::min<std::size_t>(10, datum.size())); }

// „2027-03-13“ → „13.03.2027“; anderes bleibt.
std::string anzeigetag(const std::string &iso)
{
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-')
        return iso;
    return iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4);
}

std::string liste(const std::vector<std::string> &l)
{
    std::string r;
    for (std::size_t i = 0; i < l.size() && i < kHoechstensGenannt; ++i)
        r += (i ? ", " : "") + l[i];
    return l.size() > kHoechstensGenannt ? r + ", …" : r;
}

std::string nummern(std::vector<int> l)
{
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
    std::vector<std::string> s;
    for (int n : l)
        s.push_back(n > 0 ? std::to_string(n) : "–");
    return liste(s);
}

std::vector<const Person *> personen(const Starter &s)
{
    if (s.art == StarterArt::Team)
        return {};
    std::vector<const Person *> l{&s.partner};
    if (s.art == StarterArt::Paar)
        l.push_back(&s.partnerin);
    std::erase_if(l, [](const Person *p) { return p->vorname.empty() && p->nachname.empty(); });
    return l;
}

bool nameFehlt(const Starter &s)
{
    return s.art == StarterArt::Team ? s.teamname.empty() : personen(s).size() < (s.art == StarterArt::Paar ? 2U : 1U);
}

// Sicher dieselbe: an der Nummer erkannt, nicht nur am Namen.
bool nummerGleich(const Person &a, const Person &b)
{
    return (!a.dtvId.empty() && a.dtvId == b.dtvId) || (!a.wdsfId.empty() && a.wdsfId == b.wdsfId);
}

class Pruefer {
public:
    Pruefer(const Veranstaltung &v, const Lizenzquellen &quellen) : m_v(v), m_plan(v, quellen) { m_e.umfang.resize(kPruefbereiche); }

    Veranstaltungspruefung laufe()
    {
        for (const Turnier &t : m_v.turniere) {
            const Turnierzustand z = zustandImAblauf(m_v, t);
            if (z == Turnierzustand::Ausgefallen)
                ++m_e.ausgefallen;
            else if (z != Turnierzustand::NichtBegonnen || !t.runden.empty())
                ++m_e.begonnen;
            else
                m_offen.push_back(&t);
        }
        m_e.turniere = static_cast<int>(m_offen.size());
        if (m_offen.empty())
            return m_e;
        veranstaltungsdaten();
        for (const Turnier *t : m_offen) {
            termin(*t);
            // Ein Partnerturnier wird im führenden getanzt; dort stehen Meldungen und Gericht.
            if (fuehrendesTurnier(m_v, *t))
                continue;
            starter(*t);
            start(*t);
            zulassung(*t);
            einsaetze(*t);
        }
        doppelteStarter();
        gleichzeitigGeschaetzt();
        zeitplan();
        startgeld();
        turniernummern();
        ordne();
        return m_e;
    }

private:
    void dazu(int turnierId, Bereich b, Schwere s, Stelle wo, std::string text, int id = 0, std::string wer = {})
    {
        m_e.befunde.push_back({turnierId, b, s, std::move(wer), std::move(text), wo, id});
    }
    Bereichsumfang &umfang(Bereich b) { return m_e.umfang[static_cast<std::size_t>(b)]; }
    bool offen(int turnierId) const
    {
        return std::any_of(m_offen.begin(), m_offen.end(), [&](const Turnier *t) { return t->id == turnierId; });
    }
    bool eingeplant(const Turnier &t) const
    {
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                if (p.turnierId == t.id)
                    return true;
        return false;
    }

    void veranstaltungsdaten()
    {
        const std::string von = tagVon(m_v.datumVon), bis = tagVon(m_v.datumBis);
        if (von.empty())
            dazu(0, Bereich::Termin, Schwere::Hinweis, Stelle::Veranstaltung,
                 satz("Datum der Veranstaltung fehlt; ob die Turniere hineinfallen, ist nicht geprüft."));
        else if (!bis.empty() && bis < von)
            dazu(0, Bereich::Termin, Schwere::Fehler, Stelle::Veranstaltung,
                 satz("Die Veranstaltung endet am %1, beginnt aber erst am %2.", anzeigetag(bis), anzeigetag(von)));

        if (m_v.esv.veranstaltung != 0 && (m_v.esv.status == 0 || m_v.esv.status == 1))
            dazu(0, Bereich::Starter, Schwere::Hinweis, Stelle::Veranstaltung,
                 satz("Die Startliste aus der ESV war beim letzten Abruf noch nicht final. Neu laden: „Turnier → ESV: Startliste aktualisieren …“."));

        std::set<Verband> verbaende;
        for (const Turnier *t : m_offen)
            verbaende.insert(verbandDesTurniers(*t));
        for (const Regelstandabweichung &a : pruefeRegelstand(m_v)) {
            if (!verbaende.count(a.verband) || a.art == Standabweichung::NurTexte)
                continue;
            dazu(0, Bereich::Regelwerk, Schwere::Hinweis, Stelle::Veranstaltung,
                 a.art == Standabweichung::GespeicherterStand
                     ? satz("Die in der Veranstaltung gespeicherte %1 weicht von der installierten ab. Es gilt die gespeicherte.", a.name)
                     : satz("Die Veranstaltung entstand mit einem anderen Stand der %1. Es gilt der installierte.", a.name));
        }
        const std::string bezug = bezugsdatum(m_v);
        for (const Verband verband : verbaende) {
            const std::string gewaehlt = fassungDerVeranstaltung(m_v, verband);
            const Fassungswahl passend = waehleFassungFuerDatum(verband, bezug);
            const Regelwerk *r = findeRegelwerk(verband, gewaehlt);
            if (!bezug.empty() && !passend.kennung.empty() && !passend.ersatz && r && r->herkunft == Regelherkunft::Mitgeliefert && gewaehlt != passend.kennung)
                dazu(0, Bereich::Regelwerk, Schwere::Hinweis, Stelle::Veranstaltung,
                     satz("Eingestellt ist die %1; am %2 gilt die %3.", fassungsName(verband, gewaehlt), anzeigetag(tagVon(bezug)),
                          fassungsName(verband, passend.kennung)));
        }
    }

    void termin(const Turnier &t)
    {
        ++umfang(Bereich::Termin).geprueft;
        const std::string tag = tagVon(t.datum), von = tagVon(m_v.datumVon);
        const std::string bis = m_v.datumBis.empty() ? von : tagVon(m_v.datumBis);
        const auto melde = [&](Schwere s, std::string text) { dazu(t.id, Bereich::Termin, s, Stelle::Turnierdaten, std::move(text)); };
        if (tag.empty())
            melde(Schwere::Fehler, satz("Datum fehlt."));
        else if (!von.empty() && bis >= von && (tag < von || tag > bis))
            melde(Schwere::Fehler, von == bis ? satz("Datum %1 liegt außerhalb der Veranstaltung (%2).", anzeigetag(tag), anzeigetag(von))
                                              : satz("Datum %1 liegt außerhalb der Veranstaltung (%2 bis %3).", anzeigetag(tag), anzeigetag(von), anzeigetag(bis)));
        if (const Turnier *f = fuehrendesTurnier(m_v, t); f && !tag.empty() && !f->datum.empty() && tagVon(f->datum) != tag)
            melde(Schwere::Fehler, satz("Wird mit „%1“ zusammen getanzt, steht aber an einem anderen Tag.", titelOderArt(*f)));
        if (fuehrendesTurnier(m_v, t) || eingeplant(t))
            return; // Uhrzeit und Fläche stehen im führenden Turnier oder im Zeitplan
        if (t.uhrzeit.empty())
            melde(Schwere::Hinweis, satz("Uhrzeit fehlt, auch im Zeitplan steht das Turnier nicht."));
        if (m_v.flaechen.size() > 1 && !findeFlaeche(m_v, t.flaecheId))
            melde(Schwere::Hinweis, satz("Fläche fehlt."));
    }

    struct Gemeldet {
        const Starter *s;
        int nummer;
    };

    void meldeStarter(const Turnier &t, Schwere s, std::string text, Stelle wo = Stelle::Startliste) { dazu(t.id, Bereich::Starter, s, wo, std::move(text)); }

    void starter(const Turnier &t)
    {
        std::vector<Gemeldet> da;
        std::map<int, int> jeNummer, jeStarter;
        std::vector<int> unvollstaendig;
        int ohneNummer = 0;
        for (const Meldung &m : t.meldungen) {
            const Starter *s = startet(m) ? findeStarter(m_v, m.starterId) : nullptr;
            if (!s)
                continue;
            da.push_back({s, m.startnummer});
            ++jeStarter[s->id];
            if (m.startnummer > 0)
                ++jeNummer[m.startnummer];
            else
                ++ohneNummer;
            if (nameFehlt(*s))
                unvollstaendig.push_back(m.startnummer);
        }
        umfang(Bereich::Starter).geprueft += static_cast<int>(da.size());
        starterarten(t, da);
        if (!unvollstaendig.empty())
            meldeStarter(t, Schwere::Hinweis, satz("Name fehlt oder ist unvollständig: Nr. %1.", nummern(unvollstaendig)));
        if (ohneNummer > 0)
            meldeStarter(t, Schwere::Fehler,
                         ohneNummer == 1 ? satz("Bei einem Starter fehlt die Startnummer.") : satz("Bei %1 Startern fehlt die Startnummer.", ohneNummer));
        for (const auto &[nr, zahl] : jeNummer)
            if (zahl > 1)
                meldeStarter(t, Schwere::Fehler, satz("Startnummer %1 ist %2-mal vergeben.", nr, zahl));
        for (const auto &[id, zahl] : jeStarter)
            if (zahl > 1)
                meldeStarter(t, Schwere::Fehler, satz("%1 steht %2-mal in der Startliste.", anzeigename(*findeStarter(m_v, id)), zahl));
        for (const auto &[a, b] : mitGleicherPerson(da))
            vergleicheMeldungen(t, da[a], da[b]);
    }

    void starterarten(const Turnier &t, const std::vector<Gemeldet> &da)
    {
        // Solo, Paar oder Team? Das Regelwerk sagt es je Wettbewerbsart. Kennt es die Art nicht, gilt
        // ihr Name, wenn er Solo oder Team nennt; sonst wird nicht geraten, sondern gesagt, was offen ist.
        const Regelwerk &regeln = regelnDesTurniers(m_v, t);
        const bool bekannt = regeln.wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart);
        const StarterArt soll = starterartDesTurniers(t, regeln);
        const bool ableitbar = bekannt || soll != StarterArt::Paar;
        if (!bekannt)
            dazu(t.id, Bereich::Regelwerk, Schwere::Hinweis, Stelle::Turnierdaten,
                 ableitbar ? satz("Die Wettbewerbsart „%1“ kennt das Regelwerk nicht; Klasse und Tänze sind nicht geprüft.", t.wettbewerbsart)
                           : satz("Die Wettbewerbsart „%1“ kennt das Regelwerk nicht; ob Solo, Paar oder Team, Klasse und Tänze sind nicht geprüft.", t.wettbewerbsart));
        if (const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart))
            if (const std::string x = turnierformHinweis(regeln, *w, t.turnierform); !x.empty())
                dazu(t.id, Bereich::Regelwerk, Schwere::Hinweis, Stelle::Turnierdaten, x);
        const Schwere falsch = bekannt ? Schwere::Fehler : Schwere::Hinweis; // nur am Namen: kein sicherer Widerspruch
        if (!ableitbar)
            return;
        std::map<StarterArt, std::vector<int>> andere;
        for (const Gemeldet &g : da)
            if (g.s->art != soll)
                andere[g.s->art].push_back(g.nummer);
        for (const auto &[art, l] : andere)
            if (l.size() == da.size()) // alle: dann ist eher das Turnier falsch angelegt
                meldeStarter(t, falsch, alleAnders(soll, art), Stelle::Turnierdaten);
            else
                meldeStarter(t, falsch, einigeAnders(soll, art, nummern(l)));
    }

    static std::string alleAnders(StarterArt soll, StarterArt art)
    {
        return soll == StarterArt::Paar     ? (art == StarterArt::Einzel ? satz("Paarturnier, aber alle Meldungen sind als Solo eingetragen. Wettbewerbsart prüfen.")
                                                                         : satz("Paarturnier, aber alle Meldungen sind als Team eingetragen. Wettbewerbsart prüfen."))
               : soll == StarterArt::Einzel ? (art == StarterArt::Paar ? satz("Soloturnier, aber alle Meldungen sind als Paar eingetragen. Wettbewerbsart prüfen.")
                                                                       : satz("Soloturnier, aber alle Meldungen sind als Team eingetragen. Wettbewerbsart prüfen."))
                                            : (art == StarterArt::Paar ? satz("Teamwettbewerb, aber alle Meldungen sind als Paar eingetragen. Wettbewerbsart prüfen.")
                                                                       : satz("Teamwettbewerb, aber alle Meldungen sind als Solo eingetragen. Wettbewerbsart prüfen."));
    }

    static std::string einigeAnders(StarterArt soll, StarterArt art, const std::string &nr)
    {
        return soll == StarterArt::Paar     ? (art == StarterArt::Einzel ? satz("Paarturnier, aber als Solo eingetragen: Nr. %1.", nr)
                                                                         : satz("Paarturnier, aber als Team eingetragen: Nr. %1.", nr))
               : soll == StarterArt::Einzel ? (art == StarterArt::Paar ? satz("Soloturnier, aber als Paar eingetragen: Nr. %1.", nr)
                                                                       : satz("Soloturnier, aber als Team eingetragen: Nr. %1.", nr))
                                            : (art == StarterArt::Paar ? satz("Teamwettbewerb, aber als Paar eingetragen: Nr. %1.", nr)
                                                                       : satz("Teamwettbewerb, aber als Solo eingetragen: Nr. %1.", nr));
    }

    // Dieselbe Person in zwei Meldungen. Kandidaten über Nummer oder Name, sonst wäre es bei
    // großen Feldern jeder gegen jeden.
    static std::set<std::pair<std::size_t, std::size_t>> mitGleicherPerson(const std::vector<Gemeldet> &da)
    {
        std::map<std::string, std::vector<std::size_t>> schluessel;
        for (std::size_t i = 0; i < da.size(); ++i)
            for (const Person *p : personen(*da[i].s)) {
                std::set<std::string> k{"n" + din5007(p->nachname) + "|" + din5007(p->vorname)};
                if (!p->dtvId.empty())
                    k.insert("d" + p->dtvId);
                if (!p->wdsfId.empty())
                    k.insert("w" + p->wdsfId);
                for (const std::string &x : k)
                    schluessel[x].push_back(i);
            }
        std::set<std::pair<std::size_t, std::size_t>> paare;
        for (const auto &[k, l] : schluessel)
            for (std::size_t a = 0; a < l.size(); ++a)
                for (std::size_t b = a + 1; b < l.size(); ++b)
                    if (da[l[a]].s->id != da[l[b]].s->id)
                        paare.insert(std::minmax(l[a], l[b]));
        return paare;
    }

    void vergleicheMeldungen(const Turnier &t, const Gemeldet &a, const Gemeldet &b)
    {
        const auto pa = personen(*a.s), pb = personen(*b.s);
        std::size_t gleich = 0, sicher = 0;
        std::string name;
        for (const Person *x : pa)
            for (const Person *y : pb)
                if (gleichePerson(*x, *y)) {
                    ++gleich;
                    sicher += nummerGleich(*x, *y);
                    name = x->vorname + " " + x->nachname;
                }
        if (gleich == 0)
            return;
        const std::string nr = nummern({a.nummer, b.nummer});
        if (pa.size() == pb.size() && gleich == pa.size() && (gleich > 1 || sicher > 0))
            meldeStarter(t, sicher == gleich ? Schwere::Fehler : Schwere::Hinweis, satz("%1 ist doppelt gemeldet: Nr. %2.", anzeigename(*a.s), nr));
        else if (sicher > 0 || a.s->verein.name == b.s->verein.name) // nur am Namen: gleicher Verein
            meldeStarter(t, Schwere::Hinweis, satz("%1 ist in zwei Meldungen eingetragen: Nr. %2.", name, nr));
    }

    static std::pair<Bereich, Stelle> wo(Startthema x)
    {
        switch (x) {
        case Startthema::Turnierdaten:
        case Startthema::Taenze: return {Bereich::Regelwerk, Stelle::Turnierdaten};
        case Startthema::Meldungen: return {Bereich::Zulassung, Stelle::Startliste};
        case Startthema::Startnummern: return {Bereich::Starter, Stelle::Startliste};
        case Startthema::Anwesenheit:
        case Startthema::Wertungsgericht: return {Bereich::Gericht, Stelle::Wertungsrichter};
        case Startthema::Genehmigung: return {Bereich::Gericht, Stelle::Turnierfenster};
        case Startthema::Turnierleitung: return {Bereich::Gericht, Stelle::Turnierleitung};
        case Startthema::Kombination: return {Bereich::Regelwerk, Stelle::Turnierfenster};
        }
        return {Bereich::Regelwerk, Stelle::Turnierdaten};
    }

    // Prüfung vor dem Start: dieselben Hindernisse und Hinweise wie im Turnierfenster.
    void start(const Turnier &t)
    {
        ++umfang(Bereich::Regelwerk).geprueft;
        ++umfang(Bereich::Gericht).geprueft;
        Ablaufkontext k;
        k.wettbewerbsart = regelnDesTurniers(m_v, t).wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart);
        k.sollWertungsrichter = besetzungssoll(m_v, t);
        const bool zuWenige = t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter);
        hindernisse(t, k, zuWenige);
        hinweise(t, k, zuWenige);
    }

    void hindernisse(const Turnier &t, const Ablaufkontext &k, bool zuWenige)
    {
        const auto gemeldet = std::count_if(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return startet(m); });
        for (const Starthindernis &x : starthindernisse(m_v, t, k)) {
            // Fehlen nur die Startnummern, steht das schon da.
            if (x.thema == Startthema::Meldungen && gemeldet >= 2)
                continue;
            const auto [bereich, stelle] = wo(x.thema);
            if (x.thema == Startthema::Meldungen || x.thema == Startthema::Turnierleitung || (x.thema == Startthema::Wertungsgericht && zuWenige))
                m_fehlt[x.thema == Startthema::Meldungen ? Fehlt::Meldungen : x.thema == Startthema::Turnierleitung ? fehlendeLeitung(t) : Fehlt::Gericht]
                    .push_back(m_e.befunde.size());
            dazu(t.id, x.thema == Startthema::Meldungen ? Bereich::Starter : bereich, Schwere::Fehler, stelle, x.text);
        }
    }

    void hinweise(const Turnier &t, const Ablaufkontext &k, bool zuWenige)
    {
        // Das Turnierfenster nennt auch das Urteil „zulässig“; hier ist es kein Befund.
        std::set<std::string> inOrdnung, verboten;
        for (const Turnier *p : partnerturniere(m_v, t)) {
            const Kombinationspruefung x = pruefeKombination(m_v, t, *p);
            if (x.urteil == Kombinationsurteil::Zulaessig)
                inOrdnung.insert(x.zeile + ".");
            else if (x.urteil == Kombinationsurteil::Unzulaessig)
                verboten.insert(x.zeile + ".");
        }
        const bool wdsf = verbandDesTurniers(t) == Verband::WDSF;
        if (wdsf)
            umfang(Bereich::Gericht).nichtGeprueft = satz("Aus welchen Ländern die Wertungsrichter bei WDSF-Turnieren kommen.");
        const auto beide = [](const std::vector<int> &l, int id) { return id && std::find(l.begin(), l.end(), id) != l.end(); };
        if (wdsf && beide(t.rollen.protokollIds, t.rollen.chairmanId))
            dazu(t.id, Bereich::Gericht, Schwere::Fehler, Stelle::Turnierleitung,
                 satz("Dieselbe Person als Chairperson und Protokollführer (WDSF Competition Rules C.2.5)."));
        for (const Starthinweis &x : starthinweise(m_v, t, k)) {
            // Der Wertungsrichter-Check-in ist erst am Turniertag; ohne Tänze oder mit zu wenigen
            // Wertungsrichtern steht der Fehler schon da.
            if (x.thema == Startthema::Anwesenheit || (x.thema == Startthema::Taenze && t.taenze.empty())
                || (x.wrZahl && zuWenige) || inOrdnung.count(x.text))
                continue;
            const auto [bereich, stelle] = wo(x.thema);
            if (x.thema == Startthema::Turnierleitung && t.rollen.beisitzerIds.empty())
                m_fehlt[Fehlt::Beisitzer].push_back(m_e.befunde.size());
            const bool fehler = x.schwere == Pruefhinweis::Schwere::Fehler || verboten.count(x.text);
            dazu(t.id, bereich, fehler ? Schwere::Fehler : Schwere::Hinweis, stelle, x.text);
        }
    }

    void zulassung(const Turnier &t)
    {
        Bereichsumfang &u = umfang(Bereich::Zulassung);
        const bool buch = hatStartbuchbezug(m_v, t);
        for (const Meldung &m : t.meldungen) {
            const Starter *s = startet(m) ? findeStarter(m_v, m.starterId) : nullptr;
            if (!s)
                continue;
            if (s->art == StarterArt::Team ? !s->aufstellung.empty() : buch && !s->startbuch.empty())
                ++u.geprueft;
            else if (buch || s->art == StarterArt::Team)
                ++m_ohneNachweis;
        }
        u.nichtGeprueft = m_ohneNachweis == 0   ? std::string()
                          : m_ohneNachweis == 1 ? satz("Eine Meldung ohne Startbuchdaten oder Aufstellung.")
                                                : satz("%1 Meldungen ohne Startbuchdaten oder Aufstellung.", m_ohneNachweis);

        std::vector<int> abweichend;
        for (int nr : abweichendeKlassen(m_v, t)) {
            // Beim Doppelstart nennt dessen Hinweis die Klasse schon.
            const Starter *s = starterMitNummer(m_v, t, nr);
            if (!s || pruefeDoppelstart(m_v, t, *s).klasse.empty())
                abweichend.push_back(nr);
        }
        if (!abweichend.empty())
            dazu(t.id, Bereich::Zulassung, Schwere::Hinweis, Stelle::Startliste,
                 satz("Laut Startbuch andere Startklasse: Nr. %1.", nummern(abweichend)));
        // Teams, für die noch niemand aufgestellt ist, meldet das Turnierfenster rechtzeitig.
        const bool aufgestellt = std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
            const Starter *s = startet(m) ? findeStarter(m_v, m.starterId) : nullptr;
            return s && !startende(t, 0, *s).empty();
        });
        if (aufgestellt)
            for (const std::string &x : aufstellungshinweise(m_v, t, 0))
                dazu(t.id, Bereich::Zulassung, Schwere::Hinweis, Stelle::Startliste, x);
    }

    // Gleicher Befund für mehrere Personen: eine Zeile.
    struct Einsatzzeilen {
        int turnierId;
        std::vector<std::pair<Veranstaltungsbefund, std::vector<std::string>>> zeilen;

        void dazu(Schwere s, Stelle wo, const std::string &text, const std::string &name)
        {
            for (auto &[b, namen] : zeilen)
                if (b.schwere == s && b.stelle == wo && b.text == text) {
                    if (std::find(namen.begin(), namen.end(), name) == namen.end())
                        namen.push_back(name);
                    return;
                }
            zeilen.push_back({{turnierId, Bereich::Einsaetze, s, {}, text, wo, 0}, {name}});
        }
    };

    // Eine Person in einer Rolle dieses Turniers.
    struct Einsatz {
        const Turnier &t;
        Planrolle rolle;
        std::string name;
        bool richter = false, leitung = false;
        bool breitensport = false;
        Stelle stelle() const { return richter ? Stelle::Wertungsrichter : Stelle::Turnierleitung; }
    };

    void einsaetze(const Turnier &t)
    {
        const auto gericht = wertungsgerichtslage(m_v, t, 0);
        Einsatzzeilen zeilen{t.id, {}};
        for (const Planrolle r : {Planrolle::Wertungsrichter, Planrolle::Turnierleiter, Planrolle::Beisitzer, Planrolle::Chairperson, Planrolle::Protokoll,
                                  Planrolle::Musik}) {
            const bool richter = r == Planrolle::Wertungsrichter;
            const bool leitung = !richter && r != Planrolle::Protokoll && r != Planrolle::Musik;
            for (int id : eingeteilte(t, r)) {
                const Einsatz e{t, r, nameInRolle(richter, id), richter, leitung, istBreitensportwettbewerb(t)};
                if (e.name.empty())
                    continue;
                ++umfang(Bereich::Einsaetze).geprueft;
                einsatz(e, m_plan.pruefe(t, r, id).befunde, gericht.personenAktivAmTag, zeilen);
            }
        }
        for (auto &[b, namen] : zeilen.zeilen) {
            b.wer = liste(namen);
            m_e.befunde.push_back(std::move(b));
        }
    }

    std::string nameInRolle(bool richter, int id) const
    {
        if (richter) {
            const Wertungsrichter *w = findeWertungsrichter(m_v, id);
            return w ? w->name : std::string();
        }
        const Funktionaer *f = findeFunktionaer(m_v, id);
        return f ? f->name : std::string();
    }

    void einsatz(const Einsatz &e, const std::vector<Eignungsbefund> &befunde, const std::vector<std::string> &aktiv, Einsatzzeilen &zeilen)
    {
        using Art = Eignungsbefund::Art;
        bool unklar = false, zeitUnklar = false;
        for (const Eignungsbefund &b : befunde) {
            const bool nein = b.stufe == Eignungsstufe::Nein;
            if (b.stufe == Eignungsstufe::Passt)
                continue;
            if (b.art == Art::Lizenz) {
                lizenz(e, b, zeilen);
                unklar = unklar || (!nein && !e.breitensport);
            } else if (b.grund == Eignungsbefund::Grund::Gleichzeitig) {
                gleichzeitigEingeteilt(e, b, zeilen);
            } else if (b.art == Art::Zeit) {
                if (nein)
                    zeilen.dazu(Schwere::Fehler, e.stelle(), b.text, e.name);
                zeitUnklar = zeitUnklar || (!nein && (e.richter || e.leitung));
            } else if (e.richter && (nein || e.breitensport) && !schonGenannt(e, b, aktiv)) {
                zeilen.dazu(!nein ? Schwere::Hinweis : Schwere::Fehler, e.stelle(), b.text, e.name);
            }
        }
        if (unklar)
            m_lizenzUnklar.insert(e.name);
        m_zeitUnklar += zeitUnklar;
    }

    static void lizenz(const Einsatz &e, const Eignungsbefund &b, Einsatzzeilen &zeilen)
    {
        // Für die Chairperson nennt die TSO eine eigene Lizenz (J 1.1), deren Code wir nicht kennen.
        const bool offen = e.breitensport || (e.rolle == Planrolle::Chairperson && verbandDesTurniers(e.t) == Verband::DTV);
        if (b.stufe == Eignungsstufe::Nein || e.breitensport)
            zeilen.dazu(offen ? Schwere::Hinweis : Schwere::Fehler, e.stelle(), b.text, e.name);
    }

    // Vereine (D 8.3.3) und selbst Tanzende (D 11.10) prüft schon die Prüfung vor dem Start,
    // die Tanzenden aber nur am Namen.
    static bool schonGenannt(const Einsatz &e, const Eignungsbefund &b, const std::vector<std::string> &aktiv)
    {
        using Grund = Eignungsbefund::Grund;
        return b.grund == Grund::Verein || (b.grund == Grund::TanztSelbst && std::find(aktiv.begin(), aktiv.end(), e.name) != aktiv.end());
    }

    void gleichzeitigEingeteilt(const Einsatz &e, const Eignungsbefund &b, Einsatzzeilen &zeilen)
    {
        if (!e.richter && !e.leitung)
            return; // Protokoll und Musik betreuen oft mehrere Turniere
        const bool nein = b.stufe == Eignungsstufe::Nein;
        // Geschätzt nur bei zwei verschiedenen Flächen: Auf derselben wechseln sich Turniere oft ab.
        const auto x = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &y) { return y.id == b.andererTurnierId; });
        if (!nein && (x == m_v.turniere.end() || !e.t.flaecheId || !x->flaecheId || e.t.flaecheId == x->flaecheId))
            return;
        // Wer in einem der beiden wertet, fehlt dort; die Schwere hängt nicht an der Reihenfolge.
        const bool wertet = e.richter || (x != m_v.turniere.end() && std::any_of(x->wertungsrichterIds.begin(), x->wertungsrichterIds.end(), [&](int i) {
                                const Wertungsrichter *w = findeWertungsrichter(m_v, i);
                                return w && w->name == e.name;
                            }));
        const auto [von, bis] = std::minmax(e.t.id, b.andererTurnierId);
        if (m_gleichzeitig.insert({e.name, von, bis}).second)
            zeilen.dazu(nein && wertet ? Schwere::Fehler : Schwere::Hinweis, e.stelle(), b.text, e.name);
    }

    // Dasselbe Paar zweimal in der Starterliste und beide gemeldet: zwei Startnummern, und der
    // Doppelstart fällt nicht auf.
    void doppelteStarter()
    {
        std::set<int> gemeldet;
        for (const Turnier *t : m_offen)
            for (const Meldung &m : t->meldungen)
                if (startet(m))
                    gemeldet.insert(m.starterId);
        std::map<std::string, std::vector<const Starter *>> nachName;
        for (const Starter &s : m_v.starter) {
            const auto p = personen(s);
            if (!gemeldet.count(s.id) || s.art != StarterArt::Paar || p.size() != 2)
                continue;
            std::vector<std::string> k;
            for (const Person *x : p)
                k.push_back(din5007(x->nachname) + "|" + din5007(x->vorname));
            std::sort(k.begin(), k.end());
            nachName[k[0] + "/" + k[1]].push_back(&s);
        }
        for (const auto &[k, l] : nachName)
            for (std::size_t i = 1; i < l.size(); ++i) {
                const auto a = personen(*l[0]), b = personen(*l[i]);
                const bool gleich = (gleichePerson(*a[0], *b[0]) && gleichePerson(*a[1], *b[1])) || (gleichePerson(*a[0], *b[1]) && gleichePerson(*a[1], *b[0]));
                // Beide im selben Turnier: steht schon dort.
                const bool zusammen = std::any_of(m_offen.begin(), m_offen.end(), [&](const Turnier *t) { return meldungVon(*t, l[0]->id) && meldungVon(*t, l[i]->id); });
                if (gleich && !zusammen)
                    dazu(0, Bereich::Starter, Schwere::Hinweis, Stelle::Starter,
                         satz("%1 steht zweimal in der Starterliste und ist mit beiden Einträgen gemeldet.", anzeigename(*l[0])), l[i]->id);
            }
    }

    // Dieselben Starter in zwei Turnieren zur selben Zeit, soweit eines nicht im Zeitplan steht: nach
    // Beginn und voraussichtlichen Runden, und nur auf zwei verschiedenen Flächen.
    void gleichzeitigGeschaetzt()
    {
        for (std::size_t i = 0; i < m_offen.size(); ++i)
            for (std::size_t k = i + 1; k < m_offen.size(); ++k) {
                const Turnier &a = *m_offen[i], &b = *m_offen[k];
                if (!vermutlichGleichzeitig(a, b))
                    continue;
                std::vector<int> nr;
                for (const Meldung &m : a.meldungen)
                    if (const Meldung *n = startet(m) ? meldungVon(b, m.starterId) : nullptr; n && startet(*n))
                        nr.push_back(m.startnummer);
                if (!nr.empty())
                    dazu(a.id, Bereich::Zulassung, Schwere::Hinweis, Stelle::Turnierdaten,
                         satz("Vermutlich gleichzeitig mit „%1“ auf einer anderen Fläche; in beiden gemeldet: Nr. %2.", titelOderArt(b), nummern(nr)));
            }
    }

    bool vermutlichGleichzeitig(const Turnier &a, const Turnier &b) const
    {
        const Einsatzzeit *za = m_plan.zeit(a.id), *zb = m_plan.zeit(b.id);
        if (!za || !zb || (!za->geschaetzt && !zb->geschaetzt) || !a.flaecheId || !b.flaecheId || a.flaecheId == b.flaecheId || partnerturniereSind(a, b))
            return false;
        return std::any_of(za->runden.begin(), za->runden.end(), [&](const auto &x) {
            return std::any_of(zb->runden.begin(), zb->runden.end(), [&](const auto &y) { return x.von < y.bis && y.von < x.bis; });
        });
    }

    bool partnerturniereSind(const Turnier &a, const Turnier &b) const
    {
        const auto l = partnerturniere(m_v, a);
        return std::any_of(l.begin(), l.end(), [&](const Turnier *t) { return t->id == b.id; });
    }

    // Was vom Zeitplan zu welchem Turnier gehört.
    struct Planstand {
        std::set<int> imPlan;
        std::set<std::string> planTage;
        std::map<int, std::set<std::string>> tageJe;
        std::map<int, int> ersteStelle;
        bool ohneBeginn = false;
    };

    void meldePlan(int turnierId, Schwere s, std::string text, int position, std::string wer = {})
    {
        dazu(turnierId, Bereich::Zeitplan, s, Stelle::Zeitplan, std::move(text), position, std::move(wer));
    }

    const Turnier *offenesTurnier(int id) const
    {
        const auto i = std::find_if(m_offen.begin(), m_offen.end(), [&](const Turnier *t) { return t->id == id; });
        return i == m_offen.end() ? nullptr : *i;
    }

    Planstand planstand()
    {
        Planstand l;
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen) {
                l.ohneBeginn = l.ohneBeginn || tag.beginn.empty();
                if (p.turnierId == 0)
                    continue;
                ++umfang(Bereich::Zeitplan).geprueft;
                l.imPlan.insert(p.turnierId);
                l.planTage.insert(tag.tag);
                l.tageJe[p.turnierId].insert(tag.tag);
                l.ersteStelle.try_emplace(p.turnierId, p.id);
            }
        return l;
    }

    void zeitplan()
    {
        Bereichsumfang &u = umfang(Bereich::Zeitplan);
        Planstand p = planstand();
        if (p.imPlan.empty()) {
            u.nichtGeprueft = satz("Kein Zeitplan angelegt.");
            return;
        }
        if (p.ohneBeginn)
            u.nichtGeprueft = satz("Tage ohne Beginn haben keine Uhrzeiten; dort sind Pausen und Überschneidungen nicht geprüft.");
        planregelbefunde();
        gleichzeitigeStarter();
        planabweichungen(p);
        plantage(p);
    }

    void planregelbefunde()
    {
        const auto rundeVon = [&](int positionId, const Turnier *t) -> std::string {
            const Zeitplanposition *p = findePosition(m_v.zeitplan, positionId);
            return p && t && !p->runde.empty() ? planrundenName(m_v, *t, p->runde) : std::string();
        };
        for (const Regelergebnis &r : pruefePlanregeln(m_v)) {
            if (r.regel == Planregel::Gleichzeitig) // Wertungsrichter unter Einsätze, Starter unten zusammengefasst
                continue;
            for (const Planbefund &b : r.befunde)
                if (const Turnier *t = offenesTurnier(b.turnierId))
                    meldePlan(b.turnierId, b.verstoss ? Schwere::Fehler : Schwere::Hinweis, b.text, b.positionId, rundeVon(b.positionId, t));
        }
    }

    // Starter auf zwei Flächen zugleich, je Turnierpaar eine Zeile.
    struct Treffen {
        int position = 0;
        std::set<int> starter;
    };
    using Treffenliste = std::map<std::pair<int, int>, Treffen>;

    Treffenliste treffenDerStarter() const
    {
        Treffenliste treffen;
        for (const Planueberschneidung &x : pruefeUeberschneidungen(m_v)) {
            const Zeitplanposition *a = findePosition(m_v.zeitplan, x.positionA), *b = findePosition(m_v.zeitplan, x.positionB);
            if (x.starterIds.empty() || !a || !b || !offen(a->turnierId) || !offen(b->turnierId))
                continue;
            Treffen &z = treffen[{a->turnierId, b->turnierId}];
            z.position = z.position ? z.position : x.positionA;
            z.starter.insert(x.starterIds.begin(), x.starterIds.end());
        }
        return treffen;
    }

    void gleichzeitigeStarter()
    {
        const Treffenliste treffen = treffenDerStarter();
        std::set<std::pair<int, int>> genannt;
        for (const auto &[paar, z] : treffen) {
            if (!genannt.insert(std::minmax(paar.first, paar.second)).second)
                continue;
            const Turnier *t = offenesTurnier(paar.first), *anderes = offenesTurnier(paar.second);
            std::set<int> ids = z.starter;
            if (const auto g = treffen.find({paar.second, paar.first}); g != treffen.end())
                ids.insert(g->second.starter.begin(), g->second.starter.end());
            std::vector<int> nr;
            for (int id : ids)
                if (const Meldung *m = meldungVon(*t, id))
                    nr.push_back(m->startnummer);
            meldePlan(t->id, Schwere::Hinweis, satz("Läuft teilweise gleichzeitig mit „%1“; in beiden gemeldet: Nr. %2.", titelOderArt(*anderes), nummern(nr)), z.position);
        }
    }

    void planabweichungen(Planstand &p)
    {
        std::map<int, std::pair<int, int>> abweichung; // Turnier → fehlende, entfallene Blöcke
        for (const Planabweichung &x : pruefeZeitplan(m_v))
            ++(x.art == Planabweichung::Art::Fehlt ? abweichung[x.turnierId].first : abweichung[x.turnierId].second);
        for (const auto &[id, zahl] : abweichung)
            // Ohne Meldungen ist jeder Plan eine Schätzung; dass sie fehlen, steht schon da.
            if (const Turnier *t = offenesTurnier(id);
                t && std::count_if(t->meldungen.begin(), t->meldungen.end(), [](const Meldung &m) { return startet(m); }) >= 2) {
                if (zahl.first > 0)
                    meldePlan(id, Schwere::Hinweis, satz("Im Zeitplan fehlen Runden oder die Siegerehrung (%1), gerechnet mit den Meldungen von heute.", zahl.first), p.ersteStelle[id]);
                if (zahl.second > 0)
                    meldePlan(id, Schwere::Hinweis, satz("Im Zeitplan stehen Blöcke, die es nach den Meldungen von heute nicht gibt (%1).", zahl.second), p.ersteStelle[id]);
            }
    }

    void plantage(Planstand &p)
    {
        for (const Turnier *t : m_offen) {
            const std::string tag = tagVon(t->datum);
            if (fuehrendesTurnier(m_v, *t))
                continue;
            if (!p.imPlan.count(t->id)) {
                // Nur wenn der Tag überhaupt geplant ist: Mancher plant nur den großen Tag.
                if (p.planTage.count(tag))
                    meldePlan(t->id, Schwere::Hinweis, satz("Steht nicht im Zeitplan, andere Turniere dieses Tages schon."), 0);
            } else if (!tag.empty() && !p.tageJe[t->id].count(tag)) {
                meldePlan(t->id, Schwere::Hinweis, satz("Im Zeitplan am %1, im Turnier steht der %2.", anzeigetag(*p.tageJe[t->id].begin()), anzeigetag(tag)), p.ersteStelle[t->id]);
            }
        }
    }

    void startgeld()
    {
        startgeldgrenzen();
        ohneStartgeld(startgeldluecken());
        if (umfang(Bereich::Startgeld).geprueft == 0)
            umfang(Bereich::Startgeld).nichtGeprueft = satz("In keinem Turnier ist ein Startgeld eingetragen.");
    }

    void startgeldgrenzen()
    {
        std::map<std::string, std::map<int, Cent>> jeTag; // Tag → Starter → Summe der Turniere mit Tagesgrenze (TSO C 14.1)
        std::map<std::string, const Turnier *> erstes;
        for (const Turnier *t : m_offen) {
            if (std::string x = startgeldHinweis(*t); !x.empty())
                dazu(t->id, Bereich::Startgeld, Schwere::Hinweis, Stelle::Startgeld, std::move(x));
            if (const auto g = startgeldgrenze(*t); g && g->jeTag > 0)
                for (const Meldung *m : meldungenDesTurniers(m_v, *t))
                    if (ursprungDerMeldung(*t, *m) == t->id) // gemeinsam getanzt: Startgeld und Grenze des Ursprungsturniers
                        if (const std::string tag = tagVon(t->datum); (jeTag[tag][m->starterId] += sollDerMeldung(t->startgeld, 0, *m)) > g->jeTag && !erstes[tag])
                            erstes[tag] = t;
        }
        for (const auto &[tag, t] : erstes) {
            if (!t)
                continue;
            const Startgeldgrenze g = *startgeldgrenze(*t);
            const auto &summen = jeTag[tag];
            dazu(t->id, Bereich::Startgeld, Schwere::Hinweis, Stelle::Startgeld,
                 satz("Am %1 zusammen mehr als %2 Startgeld je Turniertag (%3), Zahl der Betroffenen: %4.", anzeigetag(tag), betragText(g.jeTag), g.fundstelle,
                      static_cast<int>(std::count_if(summen.begin(), summen.end(), [&g](const auto &x) { return x.second > g.jeTag; }))));
        }
    }

    // Gemeinsam getanzt zählt schon ein einziges ohne Startgeld: Seine Paare schulden nichts.
    std::set<int> startgeldluecken()
    {
        std::set<int> luecken;
        for (const Turnier &t : m_v.turniere) {
            const auto gemeinsam = gemeinsamGetanzt(m_v, t);
            std::string x = startgeldluecke(gemeinsam);
            if (x.empty())
                continue;
            const Turnier *stelle = nullptr;
            for (const Turnier *g : gemeinsam)
                if (g->startgeld == 0 && offen(g->id)) {
                    stelle = stelle ? stelle : g;
                    luecken.insert(g->id);
                }
            if (stelle)
                dazu(stelle->id, Bereich::Startgeld, Schwere::Hinweis, Stelle::Startgeld, std::move(x));
        }
        return luecken;
    }

    // Je Verband: WDSF-Turniere rechnet mancher Ausrichter anderswo ab.
    void ohneStartgeld(const std::set<int> &luecken)
    {
        for (const Verband verband : kVerbaende) {
            std::vector<const Turnier *> ohne;
            std::size_t alle = 0;
            for (const Turnier *t : m_offen)
                if (verbandDesTurniers(*t) == verband) {
                    ++alle;
                    if (t->startgeld == 0)
                        ohne.push_back(t);
                }
            if (ohne.size() == alle)
                continue; // in keinem eingetragen: Absicht oder noch gar nicht begonnen
            umfang(Bereich::Startgeld).geprueft += static_cast<int>(alle);
            // Haben es die meisten, ist es beim Rest vermutlich vergessen; sonst ist es Absicht.
            if (ohne.size() * 2 < alle)
                for (const Turnier *t : ohne)
                    if (!luecken.count(t->id))
                        dazu(t->id, Bereich::Startgeld, Schwere::Hinweis, Stelle::Startgeld, satz("Kein Startgeld eingetragen, bei den meisten anderen Turnieren schon."));
        }
    }

    // Zweimal dieselbe Turniernummer: Das Ergebnis ginge an das falsche Turnier.
    void turniernummern()
    {
        std::map<std::pair<bool, std::string>, const Turnier *> erste;
        for (const Turnier &t : m_v.turniere)
            for (const bool wdsf : {false, true}) {
                const std::string &nr = wdsf ? t.wdsfNummer : t.turnierNummer;
                if (nr.empty() || zustandImAblauf(m_v, t) == Turnierzustand::Ausgefallen)
                    continue;
                const auto [i, neu] = erste.try_emplace({wdsf, nr}, &t);
                if (neu)
                    continue;
                const Turnier *hier = offen(t.id) ? &t : i->second, *dort = hier == &t ? i->second : &t;
                if (offen(hier->id))
                    dazu(hier->id, Bereich::Termin, Schwere::Fehler, Stelle::Turnierdaten,
                         satz("Turniernummer %1 steht auch bei „%2“.", nr, titelOderArt(*dort)));
            }
    }

    // Fehlt etwas in den meisten Turnieren, ist die Vorbereitung noch nicht so weit: eine Zeile zur
    // Veranstaltung statt derselben je Turnier, sonst gehen die übrigen Befunde darin unter.
    void sammle()
    {
        std::set<std::size_t> weg;
        std::vector<Veranstaltungsbefund> dafuer;
        for (const auto &[was, l] : m_fehlt) {
            if (l.size() < 3 || l.size() * 2 <= m_offen.size())
                continue;
            const int n = static_cast<int>(l.size()), alle = static_cast<int>(m_offen.size());
            Veranstaltungsbefund b = m_e.befunde[l.front()];
            b.turnierId = 0;
            switch (was) {
            case Fehlt::Meldungen: b.text = satz("In %1 von %2 Turnieren weniger als zwei Meldungen.", n, alle); b.stelle = Stelle::Starter; break;
            case Fehlt::Gericht: b.text = satz("In %1 von %2 Turnieren weniger als drei Wertungsrichter.", n, alle); b.stelle = Stelle::Personalplanung; break;
            case Fehlt::Turnierleiter: b.text = satz("In %1 von %2 Turnieren kein Turnierleiter.", n, alle); b.stelle = Stelle::Personalplanung; break;
            case Fehlt::Chairperson: b.text = satz("In %1 von %2 Turnieren keine Chairperson.", n, alle); b.stelle = Stelle::Personalplanung; break;
            case Fehlt::Supervisor: b.text = satz("In %1 von %2 Turnieren kein Supervisor.", n, alle); b.stelle = Stelle::Personalplanung; break;
            case Fehlt::Beisitzer: b.text = satz("In %1 von %2 Turnieren kein Beisitzer.", n, alle); b.stelle = Stelle::Personalplanung; break;
            }
            weg.insert(l.begin(), l.end());
            dafuer.push_back(std::move(b));
        }
        std::vector<Veranstaltungsbefund> neu = std::move(dafuer);
        for (std::size_t i = 0; i < m_e.befunde.size(); ++i)
            if (!weg.count(i))
                neu.push_back(std::move(m_e.befunde[i]));
        m_e.befunde = std::move(neu);
    }

    void ordne()
    {
        sammle();
        if (m_zeitUnklar > 0)
            umfang(Bereich::Einsaetze).nichtGeprueft = m_zeitUnklar == 1 ? satz("Bei einem Einsatz fehlt Uhrzeit oder Verfügbarkeit; ob er passt, ist nicht geprüft.")
                                                                        : satz("Bei %1 Einsätzen fehlt Uhrzeit oder Verfügbarkeit; ob sie passen, ist nicht geprüft.", m_zeitUnklar);
        if (!m_lizenzUnklar.empty())
            dazu(0, Bereich::Einsaetze, Schwere::Hinweis, Stelle::Personalplanung,
                 m_lizenzUnklar.size() == 1 ? satz("Die Lizenz ist noch nicht geklärt; Näheres in der Personalplanung.")
                                            : satz("Die Lizenzen sind noch nicht geklärt; Näheres in der Personalplanung."),
                 0, liste({m_lizenzUnklar.begin(), m_lizenzUnklar.end()}));
        std::map<int, int> platz{{0, -1}};
        for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
            platz.try_emplace(m_v.turniere[i].id, static_cast<int>(i));
        std::stable_sort(m_e.befunde.begin(), m_e.befunde.end(), [&](const Veranstaltungsbefund &a, const Veranstaltungsbefund &b) {
            return std::tuple(platz[a.turnierId], a.schwere, a.bereich) < std::tuple(platz[b.turnierId], b.schwere, b.bereich);
        });
        for (const Veranstaltungsbefund &b : m_e.befunde)
            ++(b.schwere == Schwere::Fehler ? umfang(b.bereich).fehler : umfang(b.bereich).hinweise);
    }

    const Veranstaltung &m_v;
    Personalplan m_plan;
    std::vector<const Turnier *> m_offen;
    std::set<std::tuple<std::string, int, int>> m_gleichzeitig; // Name, zwei Turniere
    std::set<std::string> m_lizenzUnklar;
    enum class Fehlt { Meldungen, Gericht, Turnierleiter, Chairperson, Supervisor, Beisitzer };
    static Fehlt fehlendeLeitung(const Turnier &t)
    {
        switch (verbandDesTurniers(t)) {
        case Verband::DTV: break;
        case Verband::WDSF: return Fehlt::Chairperson;
        case Verband::TAF: return Fehlt::Supervisor;
        }
        return Fehlt::Turnierleiter;
    }
    std::map<Fehlt, std::vector<std::size_t>> m_fehlt; // Stellen in m_e.befunde
    int m_ohneNachweis = 0;
    int m_zeitUnklar = 0; // Einsätze
    Veranstaltungspruefung m_e;
};

} // namespace

int Veranstaltungspruefung::fehler() const
{
    return static_cast<int>(std::count_if(befunde.begin(), befunde.end(), [](const auto &b) { return b.schwere == Befundschwere::Fehler; }));
}

int Veranstaltungspruefung::hinweise() const { return static_cast<int>(befunde.size()) - fehler(); }

Veranstaltungspruefung pruefeVeranstaltung(const Veranstaltung &v, const Lizenzquellen &quellen) { return Pruefer(v, quellen).laufe(); }

} // namespace tz

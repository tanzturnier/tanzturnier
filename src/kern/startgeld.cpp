#include "kern/startgeld.h"

#include "kern/stammdaten.h"

#include "kern/checkin.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"

#include <algorithm>
#include <cctype>
#include <map>

namespace tz {

namespace {

bool starterVorhanden(const Veranstaltung &v, int id)
{
    return std::any_of(v.starter.begin(), v.starter.end(), [id](const Starter &s) { return s.id == id; });
}

void zahlartSumme(StartgeldSumme &g, Zahlart a, Cent betrag)
{
    switch (a) {
    case Zahlart::Bar: g.bar += betrag; break;
    case Zahlart::Ueberweisung: g.ueberweisung += betrag; break;
    case Zahlart::Sonstige: g.sonstige += betrag; break;
    }
}

// Starter → Meldungen in Turnierreihenfolge, Soll, Verteilung des Bezahlten.
StartgeldStarter rechneStarter(const Veranstaltung &v, int starterId, Cent bezahlt, int buchungen)
{
    StartgeldStarter s;
    s.starterId = starterId;
    s.bezahlt = bezahlt;
    s.buchungen = buchungen;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        for (const Meldung &m : t.meldungen) {
            if (m.starterId != starterId)
                continue;
            StartgeldMeldung z;
            z.turnier = startgeldturnier(v, i, m);
            z.gemeldetIn = i;
            z.startnummer = m.startnummer;
            z.status = m.status;
            z.art = m.gebuehr.art;
            z.soll = sollDerMeldung(v.turniere[static_cast<std::size_t>(z.turnier)], m);
            s.soll += z.soll;
            s.meldungen.push_back(z);
        }
    }
    std::stable_sort(s.meldungen.begin(), s.meldungen.end(), [](const StartgeldMeldung &a, const StartgeldMeldung &b) { return a.turnier < b.turnier; });
    Cent rest = std::max<Cent>(0, bezahlt);
    for (StartgeldMeldung &z : s.meldungen) {
        z.bezahlt = std::min(rest, z.soll);
        rest -= z.bezahlt;
        z.offen = z.soll - z.bezahlt;
    }
    s.offen = std::max<Cent>(0, s.soll - s.bezahlt);
    s.ueberzahlt = std::max<Cent>(0, s.bezahlt - s.soll);
    return s;
}

} // namespace

std::optional<Startgeldgrenze> startgeldgrenze(const Turnier &t)
{
    const auto gruppe = [&t](std::initializer_list<const char *> l) {
        return std::any_of(l.begin(), l.end(), [&t](const char *x) { return t.startgruppe.starts_with(x); });
    };
    const Verband verband = verbandDesTurniers(t);
    if (verband == Verband::WDSF && gruppe({"Juvenile", "Junior", "Youth"}))
        return Startgeldgrenze{6000, 0, "TSO C 14.2"};
    if (verband != Verband::DTV)
        return std::nullopt;
    if (t.turnierform == "RLT" && gruppe({"Junioren", "Jugend"}))
        return Startgeldgrenze{t.wdsfNummer.empty() ? 2000 : 6000, 0, "TSO C 14.2"}; // zugleich WDSF-Turnier: dessen Grenze
    // Einzeltanzwettbewerb und Einladungsturnier sind Turniere II. Ordnung (F I 4.9.3, Glossar „Turnierrang“).
    if ((t.turnierform == "OT" || t.turnierform == "ET" || t.turnierform == "EL") && gruppe({"Unter 8", "Kinder", "Junioren", "Jugend"}))
        return Startgeldgrenze{1500, 3000, "TSO C 14.1"};
    return std::nullopt;
}

std::string startgeldHinweis(const Turnier &t)
{
    const auto g = startgeldgrenze(t);
    return g && t.startgeld > g->jeTurnier ? satz("Startgeld %1: in dieser Startgruppe höchstens %2 je Turnier (%3).", betragText(t.startgeld), betragText(g->jeTurnier), g->fundstelle)
                                           : std::string();
}

int startgeldturnier(const Veranstaltung &v, int turnier, const Meldung &m)
{
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    const int id = ursprungDerMeldung(t, m);
    if (id == t.id)
        return turnier;
    const auto u = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
    return u == v.turniere.end() ? turnier : static_cast<int>(u - v.turniere.begin());
}

Cent sollDerMeldung(const Turnier &t, const Meldung &m)
{
    return sollDerMeldung(t.startgeld, t.nachmeldezuschlag, m);
}

Cent sollDerMeldung(Cent startgeld, Cent zuschlag, const Meldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return 0;
    switch (m.gebuehr.art) {
    case Gebuehrart::Befreit: return 0;
    case Gebuehrart::Abweichend: return std::max<Cent>(0, m.gebuehr.betrag);
    case Gebuehrart::Vorgabe: break;
    }
    Cent soll = std::max<Cent>(0, startgeld);
    if (m.status == Meldestatus::Nachgemeldet)
        soll += std::max<Cent>(0, zuschlag);
    return soll;
}

namespace {

void nimmZahlung(Startgeldabrechnung &a, const Zahlung &z)
{
    a.gesamt.bezahlt += z.betrag;
    zahlartSumme(a.gesamt, z.art, z.betrag);
    const std::string kasse = z.benutzer.empty() ? z.rechner : z.rechner + (z.rechner.empty() ? "(" : " (") + z.benutzer + ")";
    for (StartgeldSumme *x : {&a.jeTag[z.zeitpunkt.substr(0, 10)], &a.jeKasse[kasse]}) {
        x->bezahlt += z.betrag;
        zahlartSumme(*x, z.art, z.betrag);
    }
}

// Starter in die Gesamtsummen und in die Liste
void nimmStarter(Startgeldabrechnung &a, StartgeldStarter s)
{
    a.gesamt.soll += s.soll;
    a.gesamt.offen += s.offen;
    a.gesamt.ueberzahlt += s.ueberzahlt;
    if (s.offen > 0)
        ++a.gesamt.starterMitOffen;
    a.starter.push_back(std::move(s));
}

void nimmMeldung(StartgeldTurnier &t, const StartgeldMeldung &m)
{
    t.soll += m.soll;
    t.bezahlt += m.bezahlt;
    t.offen += m.offen;
    if (m.status == Meldestatus::Abgemeldet)
        return;
    ++t.meldungen;
    if (m.offen > 0)
        ++t.offeneMeldungen;
}

std::vector<StartgeldVerein> vereinssummen(const Veranstaltung &v, const std::vector<StartgeldStarter> &starter)
{
    std::map<std::string, StartgeldVerein> vereine;
    for (const StartgeldStarter &s : starter) {
        const Starter *st = findeStarter(v, s.starterId);
        const std::string name = st ? vereinOderNation(st->verein) : std::string();
        StartgeldVerein &x = vereine[name];
        x.verein = name;
        ++x.starter;
        x.soll += s.soll;
        x.bezahlt += s.bezahlt;
        x.offen += s.offen;
    }
    std::vector<StartgeldVerein> l;
    for (auto &[name, x] : vereine)
        l.push_back(std::move(x));
    return l;
}

} // namespace

Startgeldabrechnung berechneStartgeld(const Veranstaltung &v)
{
    Startgeldabrechnung a;
    std::map<int, Cent> bezahlt;
    std::map<int, int> buchungen;
    for (const Zahlung &z : v.zahlungen) {
        bezahlt[z.starterId] += z.betrag;
        ++buchungen[z.starterId];
        nimmZahlung(a, z);
    }
    a.turniere.resize(v.turniere.size());
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        a.turniere[i].turnier = static_cast<int>(i);
    for (const Starter &st : v.starter) {
        StartgeldStarter s = rechneStarter(v, st.id, bezahlt[st.id], buchungen[st.id]);
        for (const StartgeldMeldung &m : s.meldungen)
            nimmMeldung(a.turniere[static_cast<std::size_t>(m.turnier)], m);
        if (s.soll == 0 && s.buchungen == 0)
            continue; // zählt in den Turnieren mit (z. B. befreit), steht aber nicht in der Liste
        nimmStarter(a, std::move(s));
    }
    // Buchungen ohne Eintrag in der Starterliste (z. B. Starter gelöscht):
    // eigene Zeile hinten, damit die Summen aufgehen.
    for (const auto &[id, betrag] : bezahlt)
        if (!starterVorhanden(v, id))
            nimmStarter(a, rechneStarter(v, id, betrag, buchungen[id]));
    a.vereine = vereinssummen(v, a.starter);
    return a;
}

StartgeldStarter startgeldDesStarters(const Veranstaltung &v, int starterId)
{
    Cent bezahlt = 0;
    int buchungen = 0;
    for (const Zahlung &z : v.zahlungen)
        if (z.starterId == starterId) {
            bezahlt += z.betrag;
            ++buchungen;
        }
    return rechneStarter(v, starterId, bezahlt, buchungen);
}

const Zahlung *findeZahlung(const Veranstaltung &v, const std::string &kennung)
{
    for (const Zahlung &z : v.zahlungen)
        if (z.kennung == kennung)
            return &z;
    return nullptr;
}

bool istZurueckgenommen(const Veranstaltung &v, const std::string &kennung)
{
    return nochRuecknehmbar(v, kennung) == 0
           && std::any_of(v.zahlungen.begin(), v.zahlungen.end(),
                          [&](const Zahlung &z) { return !kennung.empty() && z.ruecknahmeVon == kennung; });
}

Cent nochRuecknehmbar(const Veranstaltung &v, const std::string &kennung)
{
    const Zahlung *o = findeZahlung(v, kennung);
    if (!o || !o->ruecknahmeVon.empty())
        return 0;
    Cent rest = o->betrag;
    for (const Zahlung &z : v.zahlungen)
        if (z.ruecknahmeVon == kennung)
            rest += z.betrag;
    return std::max<Cent>(0, rest);
}

std::set<std::string> nichtNachzutragen(const std::vector<Zahlung> &fehlend, const Veranstaltung &stand)
{
    std::set<std::string> r;
    const auto fehlt = [&](const std::string &kennung) {
        return std::any_of(fehlend.begin(), fehlend.end(), [&](const Zahlung &z) { return z.kennung == kennung; });
    };
    for (const Zahlung &z : fehlend) {
        if (!z.ruecknahmeVon.empty()) {
            if (!findeZahlung(stand, z.ruecknahmeVon) && !fehlt(z.ruecknahmeVon))
                r.insert(z.kennung);
            continue;
        }
        Cent rest = z.betrag; // eine Teilerstattung gehört mit ihrer Zahlung nachgetragen
        bool gleicheArt = true; // sonst fehlten die Beträge in beiden Zahlarten
        std::vector<std::string> ruecknahmen;
        for (const Zahlung &x : fehlend)
            if (x.ruecknahmeVon == z.kennung) {
                rest += x.betrag;
                gleicheArt = gleicheArt && x.art == z.art;
                ruecknahmen.push_back(x.kennung);
            }
        if (!ruecknahmen.empty() && rest <= 0 && gleicheArt) {
            r.insert(z.kennung);
            r.insert(ruecknahmen.begin(), ruecknahmen.end());
        }
    }
    return r;
}

std::vector<const Zahlung *> zahlungenDesStarters(const Veranstaltung &v, int starterId)
{
    std::vector<const Zahlung *> r;
    for (const Zahlung &z : v.zahlungen)
        if (z.starterId == starterId)
            r.push_back(&z);
    return r;
}

std::string bucheZahlung(Veranstaltung &v, const Zahlung &z, bool *neu)
{
    if (neu)
        *neu = false;
    if (z.kennung.empty())
        return satz("Buchung ohne Kennung.");
    if (const Zahlung *alt = findeZahlung(v, z.kennung)) {
        if (alt->starterId != z.starterId || alt->betrag != z.betrag || alt->art != z.art || alt->ruecknahmeVon != z.ruecknahmeVon)
            return satz("Eine andere Buchung mit derselben Kennung ist schon vorhanden.");
        return {}; // erneut übertragen: schon gebucht
    }
    if (!starterVorhanden(v, z.starterId))
        return satz("Der Starter ist nicht (mehr) in der Starterliste.");
    if (z.ruecknahmeVon.empty()) {
        if (z.betrag <= 0)
            return satz("Der Betrag muss größer als 0 sein.");
    } else {
        const Zahlung *o = findeZahlung(v, z.ruecknahmeVon);
        if (!o)
            return satz("Die zurückzunehmende Buchung ist nicht vorhanden.");
        if (!o->ruecknahmeVon.empty())
            return satz("Eine Rücknahme kann nicht zurückgenommen werden; bitte neu buchen.");
        if (o->starterId != z.starterId)
            return satz("Die Rücknahme gehört zu einem anderen Starter.");
        const Cent rest = nochRuecknehmbar(v, o->kennung);
        if (rest == 0)
            return satz("Die Buchung wurde schon zurückgenommen.");
        if (z.betrag >= 0 || -z.betrag > rest)
            return satz("Der Betrag der Rücknahme passt nicht zur Buchung.");
    }
    v.zahlungen.push_back(z);
    if (neu)
        *neu = true;
    return {};
}

Zahlung ruecknahmeVon(const Zahlung &original, const std::string &kennung, const std::string &zeitpunkt,
                      const std::string &rechner, const std::string &benutzer)
{
    Zahlung r;
    r.kennung = kennung;
    r.starterId = original.starterId;
    r.betrag = -original.betrag;
    r.art = original.art;
    r.zeitpunkt = zeitpunkt;
    r.rechner = rechner;
    r.benutzer = benutzer;
    r.ruecknahmeVon = original.kennung;
    return r;
}

Startgeldsatz startgeldsatz(const Turnier &t)
{
    return {t.startgeld, t.nachmeldezuschlag};
}

Startgeldergebnis setzeStartgelder(Veranstaltung &v, const std::vector<Startgeldaenderung> &aenderungen,
                                   const std::function<bool(int)> &gesperrt)
{
    Startgeldergebnis e;
    for (const Startgeldaenderung &a : aenderungen) {
        const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == a.turnierId; });
        if (t == v.turniere.end()) {
            e.geloescht.push_back(a);
        } else if (gesperrt && gesperrt(a.turnierId)) {
            e.gesperrt.push_back(a);
        } else if (startgeldsatz(*t) != a.vorher) {
            e.veraltet.push_back(a);
        } else {
            t->startgeld = std::max<Cent>(0, a.nachher.startgeld);
            t->nachmeldezuschlag = std::max<Cent>(0, a.nachher.zuschlag);
            e.gesetzt.push_back({a.turnierId, a.vorher, startgeldsatz(*t)});
        }
    }
    return e;
}

std::vector<Startgeldaenderung> umgekehrt(const std::vector<Startgeldaenderung> &aenderungen)
{
    std::vector<Startgeldaenderung> r;
    for (auto a = aenderungen.rbegin(); a != aenderungen.rend(); ++a)
        r.push_back({a->turnierId, a->nachher, a->vorher});
    return r;
}

Startgeldfolgen startgeldfolgen(const Veranstaltung &v, const std::vector<Startgeldaenderung> &aenderungen)
{
    std::map<int, Startgeldsatz> neu;
    for (const Startgeldaenderung &a : aenderungen)
        neu[a.turnierId] = a.nachher;
    std::map<int, Cent> bezahlt;
    for (const Zahlung &z : v.zahlungen)
        bezahlt[z.starterId] += z.betrag;

    struct Soll {
        Cent vorher = 0, nachher = 0;
    };
    std::map<int, Soll> soll; // nur Starter, die gezahlt haben
    Startgeldfolgen f;
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        for (const Meldung &m : v.turniere[i].meldungen) {
            const Turnier &t = v.turniere[static_cast<std::size_t>(startgeldturnier(v, static_cast<int>(i), m))];
            const auto n = neu.find(t.id);
            const Cent vorher = sollDerMeldung(t, m);
            const Cent nachher = n == neu.end() ? vorher : sollDerMeldung(n->second.startgeld, n->second.zuschlag, m);
            if (n != neu.end() && m.gebuehr.art != Gebuehrart::Vorgabe && m.status != Meldestatus::Abgemeldet)
                ++f.eigeneGebuehr;
            const auto b = bezahlt.find(m.starterId);
            if (b == bezahlt.end() || b->second <= 0)
                continue;
            soll[m.starterId].vorher += vorher;
            soll[m.starterId].nachher += nachher;
            if (vorher != nachher)
                ++f.bezahlteMeldungen[t.id];
        }
    }
    for (const auto &[id, s] : soll) {
        if (s.vorher == s.nachher)
            continue;
        const Cent b = bezahlt[id];
        ++f.starter;
        f.mehrOffen += std::max<Cent>(0, s.nachher - b) - std::max<Cent>(0, s.vorher - b);
        f.mehrUeberzahlt += std::max<Cent>(0, b - s.nachher) - std::max<Cent>(0, b - s.vorher);
    }
    return f;
}

std::string betragText(Cent c)
{
    const bool negativ = c < 0;
    const unsigned long long b = negativ ? 0ULL - static_cast<unsigned long long>(c) : static_cast<unsigned long long>(c);
    std::string euro = std::to_string(b / 100);
    for (int p = static_cast<int>(euro.size()) - 3; p > 0; p -= 3)
        euro.insert(static_cast<std::size_t>(p), ".");
    const unsigned long long cent = b % 100;
    std::string r = negativ ? "\xE2\x88\x92" : ""; // „−“
    r += euro + "," + (cent < 10 ? "0" : "") + std::to_string(cent) + " \xE2\x82\xAC"; // „€“
    return r;
}

namespace {

// Ohne Leerzeichen, „€“ und „EUR“ am Ende
std::string ohneWaehrung(const std::string &text)
{
    std::string t;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text.compare(i, 3, "\xE2\x82\xAC") == 0) { // „€“
            i += 2;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (std::isspace(c))
            continue;
        t += static_cast<char>(c);
    }
    if (t.size() >= 3 && (t.compare(t.size() - 3, 3, "EUR") == 0 || t.compare(t.size() - 3, 3, "eur") == 0))
        t.resize(t.size() - 3);
    return t;
}

// Dezimaltrenner: das letzte Komma; ohne Komma ein Punkt mit 1–2 Ziffern danach.
std::size_t dezimaltrenner(const std::string &t)
{
    if (const std::size_t komma = t.rfind(','); komma != std::string::npos)
        return komma;
    const std::size_t p = t.rfind('.');
    return p != std::string::npos && t.size() - p - 1 <= 2 && t.find('.') == p ? p : std::string::npos;
}

// Tausenderpunkte nur in Dreiergruppen.
std::optional<std::string> ohneTausenderpunkte(const std::string &ganz)
{
    if (ganz.find('.') == std::string::npos)
        return ganz;
    std::string ohne;
    std::size_t gruppe = 0;
    bool erste = true;
    for (char c : ganz) {
        if (c == '.') {
            if ((erste && (gruppe == 0 || gruppe > 3)) || (!erste && gruppe != 3))
                return std::nullopt;
            erste = false;
            gruppe = 0;
            continue;
        }
        ohne += c;
        ++gruppe;
    }
    if (gruppe != 3)
        return std::nullopt;
    return ohne;
}

} // namespace

std::optional<Cent> leseBetrag(const std::string &text)
{
    const std::string t = ohneWaehrung(text);
    if (t.empty())
        return Cent{0};
    const std::size_t trenner = dezimaltrenner(t);
    const std::optional<std::string> gelesen = ohneTausenderpunkte(trenner == std::string::npos ? t : t.substr(0, trenner));
    if (!gelesen)
        return std::nullopt;
    const std::string &ganz = *gelesen;
    const std::string nach = trenner == std::string::npos ? std::string() : t.substr(trenner + 1);
    if (ganz.empty() && nach.empty())
        return std::nullopt;
    if (nach.size() > 2 || ganz.size() > 12)
        return std::nullopt;
    for (char c : ganz + nach)
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return std::nullopt;
    Cent euro = ganz.empty() ? 0 : std::stoll(ganz);
    Cent cent = 0;
    if (nach.size() == 1)
        cent = (nach[0] - '0') * 10;
    else if (nach.size() == 2)
        cent = (nach[0] - '0') * 10 + (nach[1] - '0');
    return euro * 100 + cent;
}

std::string zahlartText(Zahlart a)
{
    switch (a) {
    case Zahlart::Bar: return "bar";
    case Zahlart::Ueberweisung: return "Überweisung";
    case Zahlart::Sonstige: return "sonstige";
    }
    return {};
}

} // namespace tz

#include "kern/nachtrag.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <optional>

namespace tz {

namespace {

bool enthaelt(const std::vector<int> &l, int n) { return std::find(l.begin(), l.end(), n) != l.end(); }

std::string nummernliste(const std::vector<int> &l)
{
    std::string s;
    for (int n : l)
        s += (s.empty() ? "" : ", ") + std::to_string(n);
    return s;
}

bool laeuft(const Veranstaltung &v, const Turnier &t)
{
    const Istzeit *i = istzeitDerPosition(v, positionDerRunde(v, t.id, 0));
    return i && !i->start.empty();
}

// Die erste Runde, wie sie nach den Regeln mit genau diesem Feld entstünde. Leer, wenn sie sich nicht anlegen lässt.
std::optional<Runde> frischeRunde(const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln, const std::vector<int> &feld, const std::vector<int> &ohne,
                                  std::string *fehler)
{
    Turnier probe = t;
    for (Meldung &m : probe.meldungen) {
        if (enthaelt(feld, m.startnummer))
            m.anwesenheit = Anwesenheit::Anwesend;
        else if (enthaelt(ohne, m.startnummer))
            m.anwesenheit = Anwesenheit::FehltEntschuldigt;
    }
    // Gesperrte, die beim Anlegen ausgelassen wurden, zählen auch hier nicht mit.
    for (Meldung &m : probe.meldungen)
        if (istGesperrt(v, m.starterId) && !enthaelt(feld, m.startnummer) && m.gesetztFuerRunde < 2)
            m.anwesenheit = Anwesenheit::FehltEntschuldigt;
    if (!legeErsteRundeAn(probe, true, regeln, fehler, t.runden.front().zuQualifizieren))
        return std::nullopt;
    return probe.runden.front();
}

std::vector<int> feldMit(const Runde &r, const std::vector<int> &nummern)
{
    std::vector<int> feld = r.startnummern;
    feld.insert(feld.end(), nummern.begin(), nummern.end());
    std::sort(feld.begin(), feld.end());
    feld.erase(std::unique(feld.begin(), feld.end()), feld.end());
    return feld;
}

// So viele Paare sollen in der ersten Runde höchstens zugleich tanzen: Runde im Zeitplan vor Turnier vor Fläche.
// 0 = niemand hat etwas festgelegt; die allgemeine Vorgabe der Veranstaltung ist keine Grenze der Fläche.
int hoechstzahlZugleich(const Veranstaltung &v, const Turnier &t)
{
    int flaeche = t.flaecheId;
    const int position = positionDerRunde(v, t.id, 0);
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen)
            if (position > 0 && p.id == position) {
                if (p.paareJeGruppe > 0)
                    return p.paareJeGruppe;
                flaeche = tag.flaecheId;
            }
    if (t.zeitvorgaben.paareJeGruppe)
        return *t.zeitvorgaben.paareJeGruppe;
    const Flaeche *f = findeFlaeche(v, flaeche);
    return f ? f->maxPaare : 0;
}

} // namespace

void merkeNachmeldung(const Turnier &t, Meldung &m)
{
    m.nachmeldungOffen = !t.ausEsv && m.sonderstart == Sonderstart::Keine && verbandDesTurniers(t) == Verband::DTV;
}

bool meldungIstNachmeldung(const Turnier &t)
{
    return (!t.runden.empty() && hatAuslosung(t.runden.front()))
           || (t.ablauf.zustand == Ablaufzustand::Laeuft && verbandDesTurniers(t) == Verband::DTV);
}

void kennzeichneNachmeldung(Turnier &t, Meldung &m, const std::string &jetzt)
{
    m.status = Meldestatus::Nachgemeldet;
    merkeNachmeldung(t, m);
    vermerke(t, jetzt, "Nachmeldung", satz("Nr. %1 nachgemeldet.", m.startnummer));
}

Meldung *meldeVonHand(Veranstaltung &v, Turnier &t, int starterId, const std::string &jetzt, std::string *grund)
{
    if (std::string g = nachmeldungGesperrt(v, t, starterId); !g.empty()) {
        if (grund)
            *grund = std::move(g);
        return nullptr;
    }
    Turnier &ort = meldeort(v, t);
    const bool nach = meldungIstNachmeldung(ort);
    Meldung &m = melde(v, t, starterId);
    if (nach) {
        kennzeichneNachmeldung(ort, m, jetzt);
        merkeNachmeldung(t, m); // ob die ESV freigibt, hängt am Turnier, zu dem gemeldet wird
    }
    return &m;
}

std::vector<int> offeneNachmeldungen(const Turnier &t)
{
    std::vector<int> l;
    for (const Meldung &m : t.meldungen)
        if (m.nachmeldungOffen && m.status == Meldestatus::Nachgemeldet)
            l.push_back(m.startnummer);
    std::sort(l.begin(), l.end());
    return l;
}

void bestaetigeNachmeldungen(Turnier &t, const std::string &jetzt)
{
    for (int nr : offeneNachmeldungen(t))
        vermerke(t, jetzt, "Nachmeldung", satz("Nr. %1 ohne Freigabe der ESV nachgemeldet. Die Nachmeldung wurde nachträglich bestätigt.", nr));
    for (Meldung &m : t.meldungen)
        m.nachmeldungOffen = false;
}

namespace {

// Wie fehltInErsterRunde, aber auch nach der ersten Wertung.
std::vector<int> anwesendOhneErsteRunde(const Veranstaltung &v, const Turnier &t)
{
    if (t.runden.empty() || t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen
        || fuehrendesTurnier(v, t)) // kombiniert: getanzt wird im führenden Turnier
        return {};
    std::vector<int> fehlen = starterfeldErsteRunde(t, true, regelnDesTurniers(v, t));
    const std::vector<int> dq = disqualifizierte(t);
    std::erase_if(fehlen, [&](int nr) {
        const Starter *s = starterMitNummer(v, t, nr);
        return enthaelt(t.runden.front().startnummern, nr) || enthaelt(dq, nr) || (s && s->gesperrt); // gesperrt: tanzt nicht
    });
    return fehlen;
}

} // namespace

std::vector<int> fehltInErsterRunde(const Veranstaltung &v, const Turnier &t)
{
    return wertungsgerichtGesperrt(t) ? std::vector<int>() : anwesendOhneErsteRunde(v, t);
}

std::string nachtragHindernis(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern)
{
    if (t.runden.empty())
        return satz("Die Runde ist noch nicht angelegt.");
    const Runde &r = t.runden.front();
    const std::string name = rundenName(t, 0);
    for (int nr : nummern)
        if (const std::string grund = paarFehltHindernis(t, 0, nr); !grund.empty())
            return grund;
    if (laeuft(v, t) || wertungsgerichtGesperrt(t))
        return satz("Die %1 läuft schon.", name);
    if (t.runden.size() > 1)
        return satz("Die nächste Runde ist schon angelegt.");
    if (r.einzelvortrag)
        return satz("Die %1 hat eine Startfolge, keine Gruppen.", name);
    if (r.begegnungen)
        return satz("Die %1 besteht aus Begegnungen, nicht aus Gruppen.", name);
    if (!r.partner.empty())
        return satz("Für die %1 sind die Partner schon gelost.", name);
    if (hatAuslosung(r) && !auslosungPasst(t, r))
        return satz("Die Auslosung passt nicht zum Starterfeld.");
    const std::vector<int> feld = feldMit(r, nummern);
    std::string fehler;
    const auto neu = frischeRunde(v, t, regelnDesTurniers(v, t), feld, {}, &fehler);
    if (!neu)
        return fehler;
    // Etwa von sechs auf sieben Paare: aus General Look oder Endrunde wird eine Vorrunde.
    if (neu->art != r.art || (neu->zuQualifizieren > 0) != (r.zuQualifizieren > 0) || erfassungsart(*neu) != erfassungsart(r) || neu->startnummern != feld)
        return satz("Mit %1 Paaren beginnt das Turnier mit einer anderen Runde.", feld.size());
    return {};
}

int kreuzvorgabeMitNachtrag(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern)
{
    const Runde &r = t.runden.front();
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const auto vorher = frischeRunde(v, t, regeln, r.startnummern, fehltInErsterRunde(v, t), nullptr);
    const auto neu = frischeRunde(v, t, regeln, feldMit(r, nummern), {}, nullptr);
    return vorher && neu && vorher->zuQualifizieren == r.zuQualifizieren ? neu->zuQualifizieren : r.zuQualifizieren;
}

std::string hoechstzahlWarnung(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern)
{
    const int hoechstens = hoechstzahlZugleich(v, t);
    std::size_t paare = 0;
    if (!t.runden.empty() && hatAuslosung(t.runden.front()))
        for (const auto &tanz : t.runden.front().auslosung.gruppen)
            paare = std::max(paare, tanz.back().size() + nummern.size());
    if (hoechstens <= 0 || paare <= static_cast<std::size_t>(hoechstens))
        return {};
    return satz("Achtung: Die letzte Gruppe hat damit bis zu %1 Paare, vorgesehen sind höchstens %2.", paare, hoechstens);
}

std::string trageInErsteRundeNach(const Veranstaltung &v, Turnier &t, const std::vector<int> &nummern, const std::string &jetzt,
                                  const std::string &zugelassenVon)
{
    if (nummern.empty())
        return satz("Es fehlt niemand in der Runde.");
    if (std::string grund = nachtragHindernis(v, t, nummern); !grund.empty())
        return grund;
    const std::string name = rundenName(t, 0);
    const int vorher = t.runden.front().zuQualifizieren;
    const int kreuze = kreuzvorgabeMitNachtrag(v, t, nummern);
    const std::string warnung = hoechstzahlWarnung(v, t, nummern);
    Rundenauslosung los = t.runden.front().auslosung;
    const bool gelost = hatAuslosung(t.runden.front());
    t.runden.front().zuQualifizieren = kreuze;
    for (int nr : nummern)
        nimmFehlendesPaarAuf(t, 0, nr);
    if (gelost) {
        for (auto &tanz : los.gruppen)
            tanz.back().insert(tanz.back().end(), nummern.begin(), nummern.end());
        sortiereGruppen(los.gruppen);
        t.runden.front().auslosung = std::move(los);
    }
    for (int nr : nummern)
        vermerke(t, jetzt, "Auslosung",
                 gelost ? satz("Nr. %1 nach der Auslosung in die %2 aufgenommen: %3. Die übrigen Gruppen sind unverändert.", nr, name,
                               gruppenDesStarters(t, t.runden.front(), nr))
                        : satz("Nr. %1 nachträglich in die %2 aufgenommen.", nr, name));
    if (kreuze != vorher)
        vermerke(t, jetzt, "Auslosung", satz("%1: Kreuzvorgabe %2 statt %3 nach Aufnahme von Nr. %4.", name, kreuze, vorher, nummernliste(nummern)));
    if (!warnung.empty())
        vermerke(t, jetzt, "Auslosung", satz("%1, Aufnahme von Nr. %2: %3", name, nummernliste(nummern), warnung));
    if (!zugelassenVon.empty())
        vermerke(t, jetzt, "Entscheidung", satz("Aufnahme von Nr. %1 in die %2 zugelassen von %3.", nummernliste(nummern), name, zugelassenVon));
    return {};
}

std::string gruppenDesStarters(const Turnier &t, const Runde &r, int nr)
{
    if (!hatAuslosung(r))
        return {};
    const auto &taenze = effektiveTaenze(t, r);
    std::vector<std::size_t> gruppe;
    for (const auto &tanz : r.auslosung.gruppen) {
        const auto g = std::find_if(tanz.begin(), tanz.end(), [nr](const auto &x) { return enthaelt(x, nr); });
        gruppe.push_back(g == tanz.end() ? 0 : static_cast<std::size_t>(g - tanz.begin()) + 1);
    }
    if (std::all_of(gruppe.begin(), gruppe.end(), [&](std::size_t g) { return g == gruppe.front(); }))
        return satz("Gruppe %1 in allen Tänzen", gruppe.front());
    std::string s;
    for (std::size_t d = 0; d < gruppe.size() && d < taenze.size(); ++d)
        s += (d ? ", " : "") + satz("%1 Gruppe %2", taenze[d], gruppe[d]);
    return s;
}

std::vector<std::string> nachtragHinweise(const Veranstaltung &v, const Turnier &t)
{
    std::vector<int> fehlen = anwesendOhneErsteRunde(v, t);
    const bool gewertet = wertungsgerichtGesperrt(t);
    if (gewertet) // später noch aufgenommen (paarFehltHindernis): tanzt mit
        std::erase_if(fehlen, [&](int nr) {
            return std::any_of(t.runden.begin(), t.runden.end(), [nr](const Runde &r) { return enthaelt(r.startnummern, nr) || enthaelt(r.direktWeiter, nr); });
        });
    if (fehlen.empty())
        return {};
    std::vector<std::string> l;
    const std::string name = rundenName(t, 0);
    if (gewertet) {
        for (int nr : fehlen) {
            const Starter *s = starterMitNummer(v, t, nr);
            l.push_back(satz("Nr. %1 (%2) ist anwesend, tanzt aber nicht mit. Ohne das Paar gewertet: %3.", nr, s ? anzeigename(*s) : std::string(), name));
        }
        l.push_back(satz("Nächster Schritt: Die Turnierleitung entscheidet. Bleibt es dabei, das Paar im Check-in auf „fehlt“ stellen; dann verschwindet dieser Hinweis."));
        return l;
    }
    for (int nr : fehlen) {
        const Starter *s = starterMitNummer(v, t, nr);
        const std::string wer = s ? anzeigename(*s) : std::string();
        l.push_back(hatAuslosung(t.runden.front())
                        ? satz("Nr. %1 (%2) ist anwesend, steht aber in keiner Gruppe der %3 und auf keinem Wertungsrichterzettel.", nr, wer, name)
                        : satz("Nr. %1 (%2) ist anwesend, fehlt aber in der schon angelegten %3.", nr, wer, name));
    }
    if (laeuft(v, t))
        l.push_back(satz("Nächster Schritt: Die Turnierleitung entscheidet, denn die %1 läuft schon. War der Start ein Versehen, zuerst „Start "
                         "zurücknehmen“ wählen.",
                         name));
    else if (const std::string grund = nachtragHindernis(v, t, fehlen); grund.empty())
        l.push_back(satz("Nächster Schritt: „In die Runde aufnehmen …“. Aufgenommene tanzen in jedem Tanz in der letzten Gruppe mit, alle anderen behalten ihre Gruppen."));
    else
        l.push_back(satz("Nächster Schritt: mit „‹ Zurück“ bis zum Check-in, dort mit dem Knopf unten rechts die erste Runde neu anlegen. "
                         "Aufnehmen geht hier nicht: %1",
                         grund));
    return l;
}

std::string sperrHinweisErsteRunde(const Veranstaltung &v, const Turnier &t)
{
    if (t.runden.size() != 1 || t.ablauf.schritt != Ablaufschritt::Rundenermittlung || t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen
        || wertungsgerichtGesperrt(t) || fuehrendesTurnier(v, t) || laeuft(v, t))
        return {};
    const Runde &r = t.runden.front();
    std::vector<int> feld, ohne;
    for (int nr : r.startnummern) {
        const Starter *s = starterMitNummer(v, t, nr);
        (s && s->gesperrt ? ohne : feld).push_back(nr);
    }
    if (ohne.empty())
        return {};
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    for (int nr : fehltInErsterRunde(v, t))
        ohne.push_back(nr);
    const auto neu = frischeRunde(v, t, regeln, feld, ohne, nullptr);
    if (!neu)
        return {};
    const std::string weg = satz("Nächster Schritt: mit „‹ Zurück“ bis zum Check-in, dort mit dem Knopf unten rechts die erste Runde neu anlegen.");
    if (neu->art != r.art || istGeneralLook(*neu) != istGeneralLook(r))
        return satz("Ohne die gesperrten Paare tanzen nur %1: Damit beginnt das Turnier mit einer anderen Runde.", feld.size()) + " " + weg;
    // Eine von Hand geänderte Vorgabe bleibt Sache der Turnierleitung.
    const auto bisher = frischeRunde(v, t, regeln, r.startnummern, fehltInErsterRunde(v, t), nullptr);
    if (bisher && bisher->zuQualifizieren == r.zuQualifizieren && neu->zuQualifizieren != r.zuQualifizieren)
        return satz("Ohne die gesperrten Paare tanzen nur %1: Damit sind %2 statt %3 Kreuze vorgesehen.", feld.size(), neu->zuQualifizieren,
                    r.zuQualifizieren) + " " + weg;
    return {};
}

std::string checkinRundenhinweis(const Veranstaltung &v, const Turnier &t, int starterId, const std::string &titel)
{
    const Meldung *m = meldungVon(t, starterId);
    if (!m || t.runden.empty() || t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen
        || fuehrendesTurnier(v, t))
        return {};
    const Runde &erste = t.runden.front();
    if (wertungsgerichtGesperrt(t)) {
        // Die Runde lässt sich nicht mehr neu anlegen (R2-GV-3).
        const bool dabei = std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) { return enthaelt(r.startnummern, m->startnummer); });
        if (dabei || m->status == Meldestatus::Abgemeldet || m->anwesenheit != Anwesenheit::Anwesend)
            return {};
        return satz("„%1“: Die %2 wird schon gewertet, Nr. %3 tanzt nicht mit. Bitte gleich der Turnierleitung sagen.", titel,
                    rundenName(t, 0), m->startnummer);
    }
    // Abgemeldet, nachdem die Runde schon angelegt ist: Das Paar steht noch in Gruppen und auf Zetteln (CH3-2).
    if ((m->anwesenheit == Anwesenheit::FehltEntschuldigt || m->anwesenheit == Anwesenheit::FehltUnentschuldigt)
        && enthaelt(erste.startnummern, m->startnummer))
        return satz("„%1“: Die %2 ist schon angelegt, Nr. %3 steht noch darin. Bitte gleich der Turnierleitung sagen; sie entscheidet im "
                    "Ablauf des Turniers.",
                    titel, rundenName(t, 0), m->startnummer);
    if (!enthaelt(fehltInErsterRunde(v, t), m->startnummer))
        return {};
    return hatAuslosung(t.runden.front())
               ? satz("„%1“: Die %2 ist schon ausgelost. Nr. %3 steht in keiner Gruppe und auf keinem Wertungsrichterzettel. Bitte gleich der "
                      "Turnierleitung sagen; der nächste Schritt steht dort im Ablauf des Turniers.",
                      titel, rundenName(t, 0), m->startnummer)
               : satz("„%1“: Die %2 ist schon angelegt, Nr. %3 fehlt darin. Bitte gleich der Turnierleitung sagen; der nächste Schritt steht dort "
                      "im Ablauf des Turniers.",
                      titel, rundenName(t, 0), m->startnummer);
}

} // namespace tz

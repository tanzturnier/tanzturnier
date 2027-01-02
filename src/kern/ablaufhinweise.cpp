// Geführter Ablauf: Hinweise vor dem Start und je Schritt (kern/ablauf.h).
#include "kern/ablauf.h"
#include "kern/ablauf_intern.h"
#include "kern/satz.h"
#include "kern/ajs.h"
#include "kern/stichrunde.h"
#include "kern/trickbegrenzung.h"

#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/checkin.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/personalplan.h"
#include "kern/fundstellen.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

using namespace ablauf_intern;

namespace {

// „14:05“ aus Minuten seit 1970 (minutenAus).
std::string uhrzeitAus(long long minuten)
{
    const auto zwei = [](long long x) { return (x < 10 ? "0" : "") + std::to_string(x); };
    return zwei(minuten / 60 % 24) + ":" + zwei(minuten % 60);
}

// Reihenfolge der Startklassen (aufsteigend); -1 = unbekannt.
int klassenrang(const std::string &k)
{
    static const char *const folge[] = {"E", "D", "C", "B", "A", "S"};
    for (int i = 0; i < 6; ++i)
        if (k == folge[i])
            return i;
    return -1;
}

bool nochNichtGestartet(const Turnier &t)
{
    return (t.ablauf.zustand == Ablaufzustand::Unbestimmt || t.ablauf.zustand == Ablaufzustand::NichtBegonnen)
           && !turnierHatBegonnen(t);
}

// Zwei Turniere am selben Tag in derselben Startgruppe und Turnierart.
bool gleicheReihe(const Turnier &t, const Turnier &u)
{
    return u.id != t.id && u.startgruppe == t.startgruppe && u.turnierart == t.turnierart
           && u.datum.size() >= 10 && t.datum.size() >= 10 && u.datum.compare(0, 10, t.datum, 0, 10) == 0;
}

std::string sonderstartName(Sonderstart s)
{
    return s == Sonderstart::Aufsteiger ? "Aufsteiger" : satz("mittanzender Sieger");
}

// Meldung `m` in `t` gegen die Meldung `o` desselben Paars in `u`.
void dazuSonderstart(std::vector<std::string> &h, const Turnier &t, const Meldung &m, const Turnier &u, const Meldung &o)
{
    const int rt = klassenrang(t.startklasse), ru = klassenrang(u.startklasse);
    if (rt < 0 || ru < 0 || rt == ru)
        return;
    const bool hier = m.sonderstart != Sonderstart::Keine, dort = o.sonderstart != Sonderstart::Keine;
    if (hier && !dort && ru < rt && nochNichtGestartet(u))
        h.push_back(satz("Nr. %1 startet hier als %2 und steht noch im Turnier der niedrigeren Klasse %3 (Nr. %4): dort "
                         "aus dem Turnier nehmen (TSO F I 6.6).",
                         std::to_string(m.startnummer), sonderstartName(m.sonderstart), u.startklasse, std::to_string(o.startnummer)));
    if (dort && !hier && rt < ru && nochNichtGestartet(t))
        h.push_back(satz(
            "Nr. %1 ist im Turnier der höheren Klasse %2 als %3 gemeldet: hier aus dem Turnier nehmen (TSO F I 6.6).",
            std::to_string(m.startnummer), u.startklasse, sonderstartName(o.sonderstart)));
}

// F I 6.6, C 16.3.4: Ein Paar, das in einem Turnier als mittanzender Sieger
// oder Aufsteiger startet, steht am selben Tag in derselben Startgruppe und Turnierart
// nicht mehr in einem noch nicht begonnenen Turnier der niedrigeren Klasse. Nur Hinweis:
// aus dem Turnier nehmen entscheidet der Turnierleiter (Annahme, siehe docs/tso-2027-abgleich.md).
std::vector<std::string> sonderstartDoppelmeldungen(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::string> h;
    for (const Meldung &m : t.meldungen) {
        if (!startet(m))
            continue;
        for (const Turnier &u : v.turniere)
            if (const Meldung *o = gleicheReihe(t, u) ? meldungVon(u, m.starterId) : nullptr; o && startet(*o))
                dazuSonderstart(h, t, m, u, *o);
    }
    return h;
}

} // namespace

std::vector<std::string> doppelrollenHinweise(const Veranstaltung &v, const Turnier &t)
{
    // Wertungsrichter und Turnierleitung sind getrennte Listen: dieselbe Nummer, sonst derselbe Name.
    const auto gleich = [](const Wertungsrichter &w, const Funktionaer &f) {
        if (!w.verbandsId.empty() && !f.verbandsId.empty())
            return w.verbandsId == f.verbandsId;
        if (!w.wdsfId.empty() && !f.wdsfId.empty())
            return w.wdsfId == f.wdsfId;
        return !namensschluessel(w.name).empty() && namensschluessel(w.name) == namensschluessel(f.name);
    };
    std::vector<std::string> l;
    const auto pruefe = [&](Planrolle rolle, int id, const std::string &name) {
        const Funktionaer *f = id && rolleVorgesehen(t, rolle) ? findeFunktionaer(v, id) : nullptr;
        for (int wr : f ? t.wertungsrichterIds : std::vector<int>())
            if (const Wertungsrichter *w = findeWertungsrichter(v, wr); w && gleich(*w, *f))
                l.push_back(satz("%1 wertet in diesem Turnier und leitet es zugleich (%2). Beides zusammen ist nicht vorgesehen.", f->name, name));
    };
    pruefe(Planrolle::Turnierleiter, t.rollen.turnierleiterId, verbandDesTurniers(t) == Verband::TAF ? satz("Supervisor") : satz("Turnierleiter"));
    for (int id : t.rollen.beisitzerIds)
        pruefe(Planrolle::Beisitzer, id, satz("Beisitzer"));
    pruefe(Planrolle::Chairperson, t.rollen.chairmanId, satz("Chairperson"));
    return l;
}

namespace {

// Prüfung des Wertungsgerichts für den Ablauf, ohne das, was dort schon der
// Blocker (weiterHindernis) bzw. der Genehmigungskasten sagt.
std::vector<Pruefhinweis> gerichtshinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    Wertungsgerichtslage l = wertungsgerichtslage(v, t, k.sollWertungsrichter);
    if (const Turnierform *f = k.wettbewerbsart ? k.wettbewerbsart->turnierform(t.turnierform) : nullptr) {
        l.zulaessig = f->wertungsrichterZulaessig;
        l.genehmigungMoeglich = f->wertungsrichterGenehmigungMoeglich;
    }
    // Unzulässig oder nur mit Genehmigung: sagt die Sperre bzw. der Genehmigungskasten.
    const WrZahlPruefung z = wertungsrichterzahlImTurnier(v, t, k);
    std::vector<Pruefhinweis> h;
    if (wrZahlGeduldet(t) && (z.status == WrZahl::Unzulaessig || (z.status == WrZahl::GenehmigungNoetig && !genehmigungWrZahlBestaetigt(t))))
        h.push_back({Pruefhinweis::Schwere::Fehler, z.text, false, true});
    // WDSF: Mindestzahl der Turnierform (Rules C.3, WRL 2024 § 2). Kein Startverbot. Die 8 der Regeldatei ist
    // keine genannte Mindestzahl, sondern das kleinste Gericht der absoluten Wertung: einfacher Hinweis.
    const Wettbewerbsart *art = l.wdsf ? regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart.empty() ? "Einzel" : t.wettbewerbsart) : nullptr;
    const Turnierform *form = art ? art->turnierform(t.turnierform) : nullptr;
    const int n = static_cast<int>(t.wertungsrichterIds.size());
    const bool unterMindestzahl = form && n >= kMindestWertungsrichter && n < form->wertungsrichterMin;
    if (unterMindestzahl)
        h.push_back(form->wertungsrichterMin == 8
                        ? Pruefhinweis{Pruefhinweis::Schwere::Warnung,
                                       satz("Nur %1 Wertungsrichter; „%2“ ist mit absoluter Wertung und mindestens %3 vorgesehen.", n, form->name,
                                            form->wertungsrichterMin), false, true}
                        : Pruefhinweis{Pruefhinweis::Schwere::Fehler,
                                       satz("Nur %1 Wertungsrichter; das Regelwerk verlangt für „%2“ mindestens %3.", n, form->name,
                                            form->wertungsrichterMin), false, true});
    for (auto &p : pruefeWertungsgericht(l))
        if (!(p.abweichung && unterMindestzahl) && !(p.zahl && t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter))
            && !(p.abweichung && z.status != WrZahl::InOrdnung))
            h.push_back(std::move(p));
    for (std::string &x : doppelrollenHinweise(v, t)) {
        Pruefhinweis p{Pruefhinweis::Schwere::Warnung, std::move(x)};
        p.vermerk = true;
        h.push_back(std::move(p));
    }
    return h;
}

std::string gerichtstext(const Pruefhinweis &p)
{
    return (p.schwere == Pruefhinweis::Schwere::Fehler ? satz("Wertungsgericht: ") : std::string()) + p.text;
}

} // namespace

void vermerkeAbweichendeWrZahl(const Veranstaltung &v, Turnier &t, const Ablaufkontext &k, const std::string &jetzt)
{
    if (t.runden.empty() || !rundeGewertet(t.runden.front()))
        return;
    Turnier damals = t; // das Gericht der ersten Runde, nicht das heutige: später kann jemand ausgefallen sein
    damals.wertungsrichterIds = effektiveWertungsrichter(t, t.runden.front());
    const WrZahlPruefung z = wertungsrichterzahlImTurnier(v, damals, k);
    const bool ohneGenehmigung = z.status == WrZahl::Unzulaessig || z.status == WrZahl::GenehmigungNoetig;
    for (const Pruefhinweis &p : gerichtshinweise(v, damals, k)) {
        if (!p.vermerk && !(p.abweichung && p.schwere == Pruefhinweis::Schwere::Fehler))
            continue;
        const std::string text = !p.abweichung ? satz("Erste Runde so gewertet. %1", p.text)
                                 : ohneGenehmigung ? satz("Ohne Genehmigung mit abweichender Zahl gewertet. %1", p.text)
                                                 : satz("Erste Runde mit abweichender Zahl gewertet. %1", p.text);
        if (std::none_of(t.ablauf.vermerke.begin(), t.ablauf.vermerke.end(), [&text](const auto &x) { return x.text == text; }))
            vermerke(t, jetzt, "Wertungsgericht", text);
    }
}

std::vector<std::string> verstoesseNachErsatz(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k, int altId, int neuId)
{
    Turnier danach = t;
    std::vector<std::string> l;
    if (!setzeErsatzwertungsrichter(danach, altId, neuId))
        return l;
    // Landesverbände (D 8.3.1) und Auslandsanteil (D 8.1.4.1) sperren nicht, gehören aber in den Bericht. Annahme: Gefragt wird
    // nur, was erst der Ersatz auslöst, auch nach Turnierbeginn (R2-BC-3).
    const std::vector<Pruefhinweis> vorher = gerichtshinweise(v, t, k);
    const auto neu = [&](const Pruefhinweis &p) {
        return std::none_of(vorher.begin(), vorher.end(), [&](const Pruefhinweis &x) { return x.text == p.text; });
    };
    for (const Pruefhinweis &p : gerichtshinweise(v, danach, k))
        if (!p.abweichung && (p.schwere == Pruefhinweis::Schwere::Fehler || (p.vermerk && neu(p)))) // die Zahl ändert ein Ersatz nicht
            l.push_back(gerichtstext(p));
    return l;
}

std::vector<Startwarnung> startwarnungen(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    std::vector<Startwarnung> w;
    // Vor der ersten Wertung lässt sich das Gericht noch ändern: seine Zahl steht auch dort noch im Kasten.
    const bool erste = (t.ablauf.schritt == Ablaufschritt::Rundenermittlung || t.ablauf.schritt == Ablaufschritt::Wertung) && t.ablauf.runde == 0
                       && !wertungsgerichtGesperrt(t);
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen || t.ablauf.zustand == Ablaufzustand::Abgeschlossen
        || fuehrendesTurnier(v, t)) // kombiniert: getanzt wird im führenden Turnier
        return w;
    for (std::string &x : nachtragHinweise(v, t)) // in jedem Schritt: Sonst fällt das Paar erst am Ende auf (R4-GV-1)
        w.push_back({Startwarnung::Thema::Nachtrag, Pruefhinweis::Schwere::Warnung, std::move(x)});
    if (t.ablauf.schritt != Ablaufschritt::Pruefung && t.ablauf.schritt != Ablaufschritt::Checkin && !erste)
        return w;
    if (std::string x = sperrHinweisErsteRunde(v, t); !x.empty())
        w.push_back({Startwarnung::Thema::Sperre, Pruefhinweis::Schwere::Warnung, std::move(x)});
    for (const Pruefhinweis &p : gerichtshinweise(v, t, k))
        if (p.schwere == Pruefhinweis::Schwere::Fehler && (!erste || p.abweichung))
            w.push_back({Startwarnung::Thema::Wertungsgericht, p.schwere, gerichtstext(p)});
    if (erste)
        return w;
    for (std::string &x : doppelrollenHinweise(v, t))
        w.push_back({Startwarnung::Thema::Wertungsgericht, Pruefhinweis::Schwere::Warnung, std::move(x)});
    if (const std::string a = wrAnwesenheitsHinweis(v, t, t.wertungsrichterIds); !a.empty())
        w.push_back({Startwarnung::Thema::Anwesenheit, Pruefhinweis::Schwere::Fehler, a});
    else if (!t.wertungsrichterIds.empty() && !wrCheckinGenutzt(v, t))
        w.push_back({Startwarnung::Thema::Anwesenheit, Pruefhinweis::Schwere::Warnung,
                     satz("Noch kein Wertungsrichter als anwesend eingecheckt.")});
    if (verbandDesTurniers(t) == Verband::WDSF && v.chairKennwort.wert.empty())
        w.push_back({Startwarnung::Thema::Chairperson, Pruefhinweis::Schwere::Warnung,
                     satz("Die Chairperson hat noch kein Kennwort gesetzt (Menü „Turnier“). Ohne Kennwort lassen sich abgegebene Wertungen nicht mehr ändern.")});
    return w;
}

namespace {

// Stand der angesetzten Stichrunden um geteilte Plätze, je ein Satz: das
// Ergebnis selbst steht darüber (stichrundenText).
std::vector<std::string> stichrundenhinweise(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<std::string> l;
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins)
            continue;
        const int platz = std::max(1, s.platzVon);
        const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
        const auto &rang = a.ergebnis.rang;
        if (!a.auswertbar || stichrundeUeberholt(t, s))
            continue; // hält „Weiter“ auf und steht dort (weiterHindernis)
        if (std::any_of(rang.begin(), rang.end(), [](const Platzbereich &p) { return p.von == 1 && p.bis > 1; }))
            l.push_back(satz("Platz %1 bleibt auch nach der Stichrunde geteilt.", platz));
        else
            l.push_back(satz("Platz %1 war geteilt; durch Stichrunde entschieden.", platz));
    }
    return l;
}

} // namespace

namespace {

// Zahl der Startenden je Startgruppe gegen `starterzahlen`; im kombinierten Turnier jedes Turnier für sich.
std::vector<std::string> starterzahlHinweise(const Veranstaltung &v, const Turnier &t, const Wettbewerbsart &w, const std::string &praefix)
{
    std::vector<std::string> l;
    const auto passt = [](const std::vector<std::string> &x, const std::string &y) { return x.empty() || std::find(x.begin(), x.end(), y) != x.end(); };
    std::vector<const Turnier *> alle{&t};
    for (const Turnier *p : partnerturniere(v, t))
        alle.push_back(p);
    for (const Turnier *x : alle) {
        const auto n = static_cast<int>(std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
            return startet(m) && ursprungDerMeldung(t, m) == x->id;
        }));
        for (const Starterzahl &s : w.starterzahlen) {
            if (n == 0 || !passt(s.turnierformen, x->turnierform) || !passt(s.startgruppen, x->startgruppe) || !passt(s.startklassen, x->startklasse))
                continue;
            const std::string wo = x->startgruppe + (x->startklasse.empty() ? "" : " " + x->startklasse);
            if (n < s.mindestens)
                l.push_back(satz("%1: %2 am Start, durchgeführt wird das Turnier nur mit mindestens %3 (%4).", wo, n, s.mindestens, praefix + s.fundstelle));
            if (s.hoechstens > 0 && n > s.hoechstens)
                l.push_back(satz("%1: %2 am Start, vorgesehen sind höchstens %3 (%4).", wo, n, s.hoechstens, praefix + s.fundstelle));
        }
    }
    return l;
}

} // namespace

namespace {

using Starthinweisliste = std::vector<Starthinweis>;

void dazu(Starthinweisliste &h, Startthema thema, std::string text)
{
    h.push_back({thema, Pruefhinweis::Schwere::Warnung, std::move(text), false});
}

void dazu(Starthinweisliste &h, Startthema thema, const std::vector<std::string> &texte)
{
    for (const std::string &x : texte)
        dazu(h, thema, x);
}

void rundenfolgeUndPlaetze(Starthinweisliste &h, const Turnier &t, const Regelwerk &regeln)
{
    if (const std::string m = rundenfolgeNichtUmgesetzt(regeln, t, static_cast<int>(nummernErsteRunde(t, false).size())); !m.empty())
        dazu(h, Startthema::Turnierdaten, m);
    if (const Stichrundenregel *q = qualifikationsregel(t, regeln); q && q->zweck == "qualifikation" && t.meisterschaftsplaetze == 0) // TSO I 21.3
        dazu(h, Startthema::Turnierdaten, satz("Bei den Turnierdaten fehlt, wie viele Plätze zur Deutschen Meisterschaft berechtigen. Ohne diese Zahl "
                                               "erkennt das Programm nicht, ob eine Platzierungsrunde zur Qualifikation nötig ist."));
    if (relegationsregel(t, regeln) && t.relegation.empty()) // TSO I 24.5, 25.5
        dazu(h, Startthema::Turnierdaten, satz("Bei dieser Meisterschaft tanzen die Plätze 7 und 8 der 1. Bundesliga und die Plätze 2 und 3 der beiden "
                                               "2. Bundesligen die Relegation. Ihre Startnummern fehlen noch („Sonderfall …“, „Relegation …“)."));
}

// Veranstaltung über einen Fassungswechsel (Silvester): Die Fassung gilt je Veranstaltung, bestimmt aus dem ersten Tag.
void fassungswechsel(Starthinweisliste &h, const Veranstaltung &v, const Turnier &t)
{
    if (t.datum.size() < 10)
        return;
    const Verband verband = verbandDesTurniers(t);
    const std::string gewaehlt = fassungDerVeranstaltung(v, verband);
    const Fassungswahl tag = waehleFassungFuerDatum(verband, t.datum);
    if (!tag.ersatz && !tag.kennung.empty() && tag.kennung != gewaehlt && tag.kennung != fassungFuerDatum(verband, bezugsdatum(v))
        && mitgelieferteFassung(v, t))
        dazu(h, Startthema::Turnierdaten, satz("Am Turniertag gilt die %1, eingestellt ist die %2. Die Fassung gilt für die ganze Veranstaltung; für eine andere "
                                               "das Turnier in einer eigenen Veranstaltung anlegen.",
                                               fassungsName(verband, tag.kennung), fassungsName(verband, gewaehlt)));
}

void gerichtUndAnwesenheit(Starthinweisliste &h, const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    // Die bestätigte Genehmigung der Wertungsrichterzahl steht im Prüfpunkt der Seite
    // (wer, wann); ein zweiter Hinweis darunter wiederholte sie nur.
    for (const Pruefhinweis &p : gerichtshinweise(v, t, k))
        h.push_back({Startthema::Wertungsgericht, p.schwere, gerichtstext(p), p.abweichung});
    if (const std::string w = wrAnwesenheitsHinweis(v, t, t.wertungsrichterIds); !w.empty())
        dazu(h, Startthema::Anwesenheit, w);
    if (const std::string a = ajsWertungsrichterHinweis(regelnDesTurniers(v, t), t); !a.empty())
        dazu(h, Startthema::Wertungsgericht, a);
}

void klasseUndForm(Starthinweisliste &h, const Turnier &t, const Wettbewerbsart &w, const Regelwerk &regeln, const std::string &praefix)
{
    if (!t.startgruppe.empty() && !t.startklasse.empty() && !w.klasseZulaessig(t.startgruppe, t.startklasse, t.turnierart))
        dazu(h, Startthema::Turnierdaten, satz("Klasse %1 ist in der Startgruppe %2 nach dem Regelwerk nicht vorgesehen.", t.startklasse,
                                               t.startgruppe));
    else if (!t.startklasse.empty() && !w.klasseInFormZulaessig(t.turnierform, t.startgruppe, t.startklasse, t.turnierart))
        dazu(h, Startthema::Turnierdaten, w.klasseInFormZulaessig(t.turnierform, t.startgruppe, t.startklasse)
                                              ? satz("Klasse %1 der Startgruppe %2 ist für die Turnierform %3 in der Turnierart %4 nach dem "
                                                     "Regelwerk nicht vorgesehen.",
                                                     t.startklasse, t.startgruppe, t.turnierform, t.turnierart)
                                              : satz("Klasse %1 der Startgruppe %2 ist für die Turnierform %3 nach dem Regelwerk nicht vorgesehen.",
                                                     t.startklasse, t.startgruppe, t.turnierform));
    // Aus dem Import kann eine Form kommen, die das Regelwerk nicht führt: keine Mindestzahl, Rundenfolge und Pausen wie im Regelfall.
    if (const std::string x = turnierformHinweis(regeln, w, t.turnierform); verbandDesTurniers(t) == Verband::WDSF && !x.empty()) // nur WDSF
        dazu(h, Startthema::Turnierdaten, x);
    // Andere Form, weil dort eine andere Zahl der Wertungsrichter gilt (Formation, D 8.1.9).
    const Turnierform *f = w.turnierform(t.turnierform);
    if (const Turnierform *x = f && std::find(f->andereFormKlassen.begin(), f->andereFormKlassen.end(), t.startklasse) != f->andereFormKlassen.end()
                                   ? w.turnierform(f->andereForm) : nullptr)
        dazu(h, Startthema::Turnierdaten, satz("Startklasse %1: Zu prüfen ist, ob die Turnierform „%2“ gemeint ist. Dort werten %3 statt %4 "
                                               "Wertungsrichter (%5).", t.startklasse, x->name, x->wertungsrichterSoll, f->wertungsrichterSoll,
                                               praefix + f->andereFormFundstelle));
}

// Zusammen durchzuführende Startgruppen und Startklassen (F III 70.6, 70.7, 71.6, 71.7).
void zusammenlegungen(Starthinweisliste &h, const Turnier &t, const Wettbewerbsart &w, const std::string &praefix)
{
    const auto zusammen = [&](const Zusammenlegung &z, const std::string &was) {
        dazu(h, Startthema::Turnierdaten, satz("%1 wird zusammen durchgeführt als „%2“; getrennt nur mit Genehmigung des LTV auf Antrag (%3).", was,
                                               z.name, praefix + z.fundstelle));
    };
    if (const Zusammenlegung *z = Wettbewerbsart::zusammenMit(w.gruppenZusammen, t.startgruppe, t.turnierform))
        zusammen(*z, t.startgruppe);
    if (const Zusammenlegung *z = Wettbewerbsart::zusammenMit(w.klassenZusammen, t.startklasse, t.turnierform, t.startgruppe, &w))
        zusammen(*z, satz("Klasse %1", t.startklasse));
}

void tanzabweichung(Starthinweisliste &h, const Turnier &t, const Wettbewerbsart &w)
{
    const auto soll = w.taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    if (soll.empty() || istBreitensportwettbewerb(t) // dort legt die Ausschreibung die Tänze fest
        || w.taenzeRegelgerecht(t.taenze, t.turnierart, t.startklasse, t.startgruppe))
        return;
    if (const int n = w.tanzanzahl(t.turnierart, t.startklasse, t.startgruppe))
        dazu(h, Startthema::Taenze, satz("Tänze weichen vom Regelwerk ab (%1 %2: Anzahl %3, wählbar %4).", t.startklasse, t.turnierart, n,
                                         verbinde(soll, ", ")));
    else
        dazu(h, Startthema::Taenze, satz("Tänze weichen vom Regelwerk ab (%1 %2: %3).", t.startklasse, t.turnierart, verbinde(soll, ", ")));
}

void meldungenUndNummern(Starthinweisliste &h, const Veranstaltung &v, const Turnier &t, const Regelwerk &regeln)
{
    dazu(h, Startthema::Meldungen, sonderstartDoppelmeldungen(v, t));
    for (const std::string &n : {wdsfNummernHinweis(v, t), nummernkonfliktHinweis(v, t)})
        if (!n.empty())
            dazu(h, Startthema::Startnummern, n);
    // Equality-Paare (TSO 2027 Anhang 8): Zulassung nur als Hinweis.
    dazu(h, Startthema::Meldungen, zulassungshinweiseImTurnier(v, t));
    // Doppelstart (TSO F I 5.3): nur Auffälliges, als Hinweis.
    dazu(h, Startthema::Meldungen, doppelstarthinweiseImTurnier(v, t));
    // Kombiniertes Turnier (TSO F I 6.1/6.2): Zulässigkeit, Genehmigung.
    dazu(h, Startthema::Kombination, kombinationshinweise(v, t));
    // Rundenfolge, zu der die TSO schweigt oder sich widerspricht (F I 6.5.1.2, 6.5.4.6).
    if (verbandDesTurniers(t) == Verband::DTV && !istBreitensportwettbewerb(t))
        dazu(h, Startthema::Meldungen, rundenfolgeHinweise(t, static_cast<int>(nummernErsteRunde(t, false).size()), regeln));
    // Sternchenpaare (F I 4.2.4, 4.4.4, 6.5.4.7): Schwelle, Tabelle 4.2.4.5, Kreuzvorgabe.
    dazu(h, Startthema::Meldungen, sternchenHinweise(t, regeln));
}

} // namespace

std::vector<Starthinweis> starthinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    Starthinweisliste h;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    rundenfolgeUndPlaetze(h, t, regeln);
    fassungswechsel(h, v, t);
    gerichtUndAnwesenheit(h, v, t, k);
    if (const Wettbewerbsart *w = k.wettbewerbsart) {
        const std::string praefix = regeln.regeln.fundstellenPraefix + " ";
        klasseUndForm(h, t, *w, regeln, praefix);
        dazu(h, Startthema::Meldungen, starterzahlHinweise(v, t, *w, praefix)); // I 5, 54.5.4
        zusammenlegungen(h, t, *w, praefix);
        tanzabweichung(h, t, *w);
    }
    if (t.rollen.beisitzerIds.empty() && beisitzerVorgesehen(t))
        dazu(h, Startthema::Turnierleitung, satz("Kein Beisitzer benannt."));
    meldungenUndNummern(h, v, t, regeln);
    return h;
}

namespace {

using Texte = std::vector<std::string>;

void haengeAn(Texte &h, const Texte &texte) { h.insert(h.end(), texte.begin(), texte.end()); }

// WDSF: Kreuz für ein Paar, das nicht getanzt hat. Die Chairperson entscheidet, ob es dabei bleibt (annahmen.h WDSF-K1).
void umsetzbareKreuzeDerRunde(Texte &h, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    std::string zettel;
    for (std::size_t j = 0; j < ids.size(); ++j)
        if (!umsetzbareKreuze(t, r, ids[j]).empty()) {
            const Wertungsrichter *x = findeWertungsrichter(v, ids[j]);
            zettel += (zettel.empty() ? "" : ", ") + (x && !x->kennung.empty() ? x->kennung : wrKennung(static_cast<int>(j)));
        }
    if (!zettel.empty())
        h.push_back(satz("Zettel %1: Kreuz für ein Paar, das nicht getanzt hat. Es zählt nicht. Die Chairperson kann es beim Erfassen der "
                         "Wertungen umsetzen lassen („Sonderfall …“, „Kreuze umsetzen …“).", zettel));
}

// Was nicht nur in einem Schritt steht, vor den Hinweisen des Schritts.
void uebergreifendeHinweise(Texte &h, const Veranstaltung &v, const Turnier &t, const Runde *r, int ri)
{
    const Ablaufschritt schritt = t.ablauf.schritt;
    for (const Meldung &m : t.meldungen) // in jedem Schritt: Eine vergessene Sperre fehlte sonst im Ergebnis
        if (istGesperrt(v, m.starterId))
            h.push_back(satz("Nr. %1 ist vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter.", m.startnummer));
    if (schritt != Ablaufschritt::Pruefung) // dort in starthinweise
        if (std::string x = partnermeldungenHinweis(v, t); !x.empty())
            h.push_back(std::move(x));
    // Nach einer Korrektur schon beim Werten und beim Ergebnis sagen, nicht erst am Turnierende (kern/abschluss.cpp).
    if (schritt == Ablaufschritt::Wertung || schritt == Ablaufschritt::Endrundenergebnis)
        for (int davor = 0; davor < ri; ++davor)
            if (feldNachKorrekturOffen(t, davor, regelnDesTurniers(v, t)))
                h.push_back(satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden",
                                 rundenName(t, davor + 1), rundenName(t, davor)));
    if (!r || (schritt != Ablaufschritt::Wertung && schritt != Ablaufschritt::Qualifikation))
        return;
    umsetzbareKreuzeDerRunde(h, v, t, *r);
    if (ri + 1 == std::ssize(t.runden))
        if (const std::string x = uneingecheckteGesetzte(t, ri, regelnDesTurniers(v, t)); !x.empty())
            h.push_back(x);
}

std::string nummernliste(const std::vector<int> &nummern)
{
    Texte nr;
    for (int n : nummern)
        nr.push_back(std::to_string(n));
    return verbinde(nr, ", ");
}

// Sternchenpaare (DM/RLT, F I 4.2.4, 4.4.4): nicht in der ersten Runde;
// sie müssen erst vor dem Anlegen ihrer Zwischenrunde eingecheckt sein.
void sternchenBeimCheckin(Texte &h, const Turnier &t, const Regelwerk &regeln)
{
    const auto sterne = sternchenpaare(t, regeln, true, true);
    if (!t.runden.empty() || sterne.empty())
        return;
    h.push_back(satz("%1 %2 nicht in der Vorrunde und %3 erst in der Zwischenrunde ein, für die sie gesetzt sind "
                     "(Startnummern %4; TSO F I 4.2.4/4.4.4).",
                     sterne.size(), (sterne.size() == 1 ? satz("Sternchenpaar tanzt") : satz("Sternchenpaare tanzen")),
                     (sterne.size() == 1 ? "steigt" : "steigen"), nummernliste(sterne)));
}

// WDSF Open: bestätigte Freilose (Meldung::gesetztFuerRunde, z. B. aus dem Import)
// sichtbar machen – sie fehlen in der ersten Runde und steigen in der zweiten ein.
void freiloseBeimCheckin(Texte &h, const Turnier &t, const Regelwerk &rw)
{
    if (!t.runden.empty() || !wdsfMitFreilosen(t, rw))
        return;
    const auto frei = wdsfGesetztePaare(t, false);
    if (!frei.empty())
        h.push_back(satz(
            "%1 %2 erst in der zweiten Runde ein (Startnummern %3).", frei.size(),
            (frei.size() == 1 ? satz("Paar hat ein Freilos und steigt") : satz("Paare haben ein Freilos und steigen")),
            nummernliste(frei)));
    const int gemeldet = static_cast<int>(nummernErsteRunde(t, false).size());
    if (wdsfPlanIstVorschlag(t, gemeldet, rw))
        h.push_back(satz("Für %1 Paare hat die WDSF keine Rundentabelle: Die Rundenfolge ist ein Vorschlag. Von der Runde mit 96 Paaren an tanzen alle; "
                         "zusätzliche Freilose bestätigt der Sports Director.", gemeldet));
    if (const int max = wdsfHoechstensGesetzt(t, gemeldet, rw); max >= 0 && static_cast<int>(frei.size()) > max)
        h.push_back(max == 0 ? satz("Das WDSF Competition Management sieht bei %1 Paaren keine Freilose vor.", gemeldet)
                             : satz("Das WDSF Competition Management sieht bei %1 Paaren höchstens %2 Freilose vor.",
                                    gemeldet, max));
}

void beginnVorDerZeit(Texte &h, const Turnier &t, const std::string &jetzt)
{
    if (t.datum.empty() || t.uhrzeit.empty())
        return;
    const long long angesetzt = minutenAus(t.datum + "T" + t.uhrzeit);
    const long long nun = minutenAus(jetzt);
    if (angesetzt >= 0 && nun >= 0 && nun < angesetzt)
        h.push_back(verbandDesTurniers(t) == Verband::WDSF
                        ? satz("Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung der Chairperson, bitte vermerken.", t.uhrzeit)
                        : satz("Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung des Turnierleiters, bitte vermerken.", t.uhrzeit));
}

void checkinHinweise(Texte &h, const Veranstaltung &v, const Turnier &t, const std::string &jetzt)
{
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    haengeAn(h, sonderstartDoppelmeldungen(v, t));
    for (const std::string &n : {wdsfNummernHinweis(v, t), nummernkonfliktHinweis(v, t)})
        if (!n.empty())
            h.push_back(n);
    haengeAn(h, zulassungshinweiseImTurnier(v, t)); // Equality-Paare (Anhang 8)
    haengeAn(h, doppelstarthinweiseImTurnier(v, t)); // Doppelstart (F I 5.3)
    sternchenBeimCheckin(h, t, regeln);
    freiloseBeimCheckin(h, t, regeln);
    if (const std::string x = t.runden.empty() ? uneingecheckteGesetzte(t, -1, regeln) : std::string(); !x.empty())
        h.push_back(x);
    beginnVorDerZeit(h, t, jetzt);
    // WR-Check-in: nur Hinweis, nur wenn am Tag schon jemand eingecheckt ist.
    if (const std::string w = wrAnwesenheitsHinweis(v, t, t.wertungsrichterIds); !w.empty())
        h.push_back(w);
}

void rundenermittlungHinweise(Texte &h, const Veranstaltung &v, const Turnier &t, const Runde *r, int ri, const std::string &jetzt)
{
    if (r) // WR-Check-in vor dem Start der Runde (nur Hinweis)
        if (const std::string w = wrAnwesenheitsHinweis(v, t, effektiveWertungsrichter(t, *r)); !w.empty())
            h.push_back(w);
    if (ri <= 0)
        return;
    const int m = minutenSeitRundenende(t, ri - 1, jetzt);
    const Pausenvorgabe p = pausenvorgabe(t, ri - 1, regelnDesTurniers(v, t));
    if (m < 0 || m >= p.minuten)
        return;
    const std::string uhr = uhrzeitAus(minutenAus(t.runden[static_cast<size_t>(ri) - 1].beendet) + p.minuten);
    const std::string fs = !p.fundstelle.empty() ? p.fundstelle
                           : tsoFundstelle(regelnDesTurniers(v, t), p.nachGeneralLook ? Fundstelle::GeneralLookPause
                                                                                    : Fundstelle::PauseZwischenRunden);
    h.push_back(p.pflicht ? satz("Frühestens ab %1 Uhr (%2 %3 Minuten, %4).",
                                 uhr, satz("Pause mindestens"), p.minuten, fs)
                          : satz("Empfohlen ab %1 Uhr (Pause %2 Minuten, %3).",
                                 uhr, p.minuten, fs));
}

// Eine Zeile mit den betroffenen Zetteln statt einer je Tanz und Wertungsrichter;
// nur erfasste Zettel, ein noch leerer ist keine Abweichung. Die Zahlen je Tanz
// zeigt der Zettel selbst.
void abweichendeKreuzzahl(Texte &h, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    std::string zettel;
    for (std::size_t j = 0; j < ids.size(); ++j) {
        if (zettelzustand(t, r, ids[j]) != Zettelzustand::Abweichend)
            continue;
        const Wertungsrichter *x = findeWertungsrichter(v, ids[j]);
        zettel += (zettel.empty() ? "" : ", ") + (x && !x->kennung.empty() ? x->kennung : std::to_string(j + 1));
    }
    if (!zettel.empty())
        h.push_back(verbandDesTurniers(t) == Verband::DTV
                        ? satz("Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet, TSO F I 6.7.3).",
                               r.zuQualifizieren, zettel)
                        : satz("Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet).", r.zuQualifizieren, zettel));
}

// Nur bei absoluter Wertung: Sonst stehen die Vermerke dieser Runde einzeln unter dem Zettel.
void ajsVermerke(Texte &h, const Runde &r)
{
    if (!r.ausfaelle.empty())
        h.push_back(satz("%1 Ausfall/Ausfälle in dieser Runde vermerkt.", r.ausfaelle.size()));
    if (r.schrittvermerke.empty())
        return;
    int dq = 0;
    for (const Schrittvermerk &s : r.schrittvermerke)
        dq += s.disqualifikation;
    h.push_back(satz("Schrittbegrenzung: %1 Verwarnung(en), %2 Disqualifikation(en) in dieser Runde vermerkt.",
                     r.schrittvermerke.size() - dq, dq));
}

void wertungshinweise(Texte &h, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    if (!istKreuzrunde(r))
        haengeAn(h, werteEndrundeImTurnier(t, r).hinweise);
    else if (r.eingabeart == Eingabeart::Einzelkreuze)
        abweichendeKreuzzahl(h, v, t, r);
    if (istAjsRunde(r))
        ajsVermerke(h, r);
    // Schrittbegrenzung (TSO F I 10): Prüfung aller Vermerke.
    for (const auto &p : pruefeSchrittbegrenzung(t, regelnDesTurniers(v, t)))
        h.push_back(satz("Schrittbegrenzung: %1", p.text));
    for (const auto &p : pruefeTrickbegrenzung(t, regelnDesTurniers(v, t))) // TSO G I 8.3.1
        h.push_back(p.text);
}

// Vor dem Anlegen der nächsten Runde: Danach tanzt das Paar weiter. Befund R5-BC-1.
void liftHinweise(Texte &h, const Turnier &t, const Runde &r)
{
    const std::vector<Ausfall> ausfaelle = alleAusfaelle(t);
    for (const Liftmehrheit &x : liftMehrheitInKreuzrunde(t, r))
        if (std::none_of(ausfaelle.begin(), ausfaelle.end(),
                         [&](const Ausfall &a) { return a.startnummer == x.startnummer && a.art == Ausfallart::Disqualifikation; }))
            h.push_back(satz("Nr. %1, %2: Mehrheit der Wertungsrichter erkennt Lift – Disqualifikation Pflicht (TSO F I 6.7.2)", x.startnummer, x.tanz));
}

void qualifikationshinweise(Texte &h, const Turnier &t, const Runde &r, int ri, const Regelwerk &regeln)
{
    liftHinweise(h, t, r);
    const Schnittanalyse a = schnittanalyse(t, ri, regeln);
    const bool wdsfOpen = nachWdsfPlan(t, regeln);
    // Schreibt das Regelwerk den gewählten Schnitt vor, gibt es nichts zu entscheiden.
    const int o = schnittoption(a, r.schnitt);
    const bool vorgeschrieben = o >= 0 && a.optionen[static_cast<std::size_t>(o)].zulaessigkeit == Zulaessigkeit::Pflicht;
    if (a.basis.platzgleichheitAmTeiler && !vorgeschrieben)
        h.push_back(
            wdsfOpen ? satz("Platzgleichheit am Schnitt (WDSF E.8.1.2).")
            : !r.direktWeiter.empty()
                ? satz("Platzgleichheit am Schnitt der Hoffnungsrunde.")
                : satz("Platzgleichheit am Teiler: mehr Paare als vorgesehen können weiterkommen (TSO F I 6.5.4.3)."));
    if (!stichrundeNachRunde(t, ri, r.schnitt > 0 ? r.schnitt : static_cast<int>(a.basis.starter.size()), regeln).empty())
        h.push_back(satz("Stichrunde wegen Gleichstand über einen Meisterschaftsplatz ist Pflicht (%1).",
                         fundstelle(regeln, Fundstelle::StichrundePflicht)));
    if (a.vorschlag < 0)
        h.push_back(
            wdsfOpen ? satz("Die Chairperson entscheidet über den Finalschnitt und vermerkt ihre Begründung.")
                     : satz("Die TSO regelt diesen Fall nicht ausdrücklich: der Turnierleiter entscheidet mit Begründung."));
    if (ri + 1 < static_cast<int>(t.runden.size()) && r.schnitt >= mindestschnitt(t, r)
        && folgerundeWeichtAb(t, ri, r.schnitt, regeln))
        h.push_back(satz("Die schon angelegte nächste Runde hat ein anderes Starterfeld und wird beim Weiter ersetzt."));
}

// Eigener Ablauf: Stichrunde nur um die dort genannten Plätze.
void ergebnisMitEigenenPlaetzen(Texte &h, const Turnier &t, const Endrundenauswertung &e, const Regelwerk &rw)
{
    const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw);
    haengeAn(h, e.hinweise);
    if (a.siegerDisqualifiziert)
        h.push_back(satz("Der Sieger ist disqualifiziert: Das Regelwerk sieht einen Redance der beiden Nächsten um Platz 1 vor."));
    else if (a.moeglich)
        h.push_back(satz("Platz %1 ist geteilt: Das Regelwerk sieht eine Stichrunde vor.", platzText(a.platz)));
    else if (const auto st = stichrundenhinweise(t, rw); !st.empty())
        haengeAn(h, st);
    else if (stichrundeIndex(t, Stichrundenzweck::PlatzEins) < 0
             && std::any_of(e.ergebnis.plaetze.begin(), e.ergebnis.plaetze.end(), [](const Endplatz &p) { return p.geteilt; }))
        h.push_back(satz("Mindestens ein Platz bleibt geteilt; eine Stichrunde sieht das Regelwerk dafür nicht vor."));
}

void geteilterPlatzEins(Texte &h, const Turnier &t, const Runde &r, const Regelwerk &rw)
{
    if (const auto st = stichrundenhinweise(t, rw); !st.empty())
        haengeAn(h, st);
    else if (const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw); a.moeglich) {
        if (bleibtGeteilt(t, a)) // sonst sagt es das Hindernis vor „Weiter“
            h.push_back(satz("Platz 1 bleibt geteilt."));
    } else if (stichrundeIndex(t, Stichrundenzweck::PlatzEins) < 0 && !ajsEinstufung(r.ajs.regeln)) // sonst steht der Stand vor „Weiter“
        h.push_back(satz("Platz 1 ist geteilt. %1", gleichstandPlatzEinsHinweis(rw)));
}

void ergebnishinweise(Texte &h, const Turnier &t, const Runde &r, int ri, const Regelwerk &rw)
{
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    if (!e.auswertbar)
        return;
    if (!r.plaetze.leer() && !stichrundeNachWahl(t, rw)) {
        ergebnisMitEigenenPlaetzen(h, t, e, rw);
        return;
    }
    // Aus dem Gesamtergebnis: Nach einer Disqualifikation können andere auf Platz 1 aufrücken (WDSF).
    const Gesamtergebnis ohneStich = gesamtergebnisOhneStichrunden(t);
    const auto ersten = std::count_if(ohneStich.zeilen.begin(), ohneStich.zeilen.end(), [](const Ergebniszeile &z) {
        return z.status == Ergebnisstatus::Platziert && z.platz.von == 1;
    });
    if (ersten > 1)
        geteilterPlatzEins(h, t, r, rw);
    if (std::any_of(ohneStich.zeilen.begin(), ohneStich.zeilen.end(), [ri](const Ergebniszeile &z) {
            return z.status == Ergebnisstatus::Platziert && z.letzteRunde == ri && z.platz.geteilt() && z.platz.von >= 2;
        }))
        h.push_back(satz("Mindestens ein Platz ist nach allen Skating-Regeln geteilt."));
}

} // namespace

std::vector<std::string> schrittHinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k,
                                         const std::string &jetzt)
{
    Texte h;
    const int ri = t.ablauf.runde;
    const Runde *r = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<size_t>(ri)] : nullptr;
    uebergreifendeHinweise(h, v, t, r, ri);
    switch (t.ablauf.schritt) {
    case Ablaufschritt::Pruefung:
        for (Starthinweis &x : starthinweise(v, t, k))
            h.push_back(std::move(x.text));
        break;
    case Ablaufschritt::Checkin:
        checkinHinweise(h, v, t, jetzt);
        break;
    case Ablaufschritt::Rundenermittlung:
        rundenermittlungHinweise(h, v, t, r, ri, jetzt);
        break;
    case Ablaufschritt::Wertung:
        if (r)
            wertungshinweise(h, v, t, *r);
        break;
    case Ablaufschritt::Qualifikation:
        if (r && istKreuzrunde(*r) && !folgtHoffnungsrunde(t, ri))
            qualifikationshinweise(h, t, *r, ri, regelnDesTurniers(v, t));
        break;
    case Ablaufschritt::Endrundenergebnis:
        if (r && !istKreuzrunde(*r))
            ergebnishinweise(h, t, *r, ri, regelnDesTurniers(v, t));
        break;
    case Ablaufschritt::Turnierende:
        haengeAn(h, abschlusslageImTurnier(v, t, k.abschluss).wertungsgerichtHinweise);
        break; // die offenen Punkte stehen in der Liste der Seite, nicht noch einmal als Hinweis
    }
    return h;
}

} // namespace tz

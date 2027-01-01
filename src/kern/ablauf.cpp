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

namespace ablauf_intern {

// Hülle über der Facette Erfassung (kern/verfahren.h, Entwurf 5.1): Kreuzrunde =
// Kreuze werden erfasst; AJS-Runden und Endrunden nicht.
bool istKreuzrunde(const Runde &r) { return erfassungsart(r) == Erfassungsart::Kreuze; }

// Minuten seit 1970 aus "JJJJ-MM-TTTHH:MM[:SS]"; -1 bei Formfehler.
long long minutenAus(const std::string &iso)
{
    int j = 0, mo = 0, ta = 0, h = 0, mi = 0;
    // std::from_chars statt sscanf (MSVC C4996, unabhängig von Locale).
    const char *p = iso.data();
    const char *const ende = p + iso.size();
    const auto lies = [&](int &wert, char trenner) {
        const auto [q, ec] = std::from_chars(p, ende, wert);
        if (ec != std::errc() || q == p)
            return false;
        p = q;
        if (trenner) {
            if (p == ende || *p != trenner)
                return false;
            ++p;
        }
        return true;
    };
    if (!lies(j, '-') || !lies(mo, '-') || !lies(ta, 'T') || !lies(h, ':') || !lies(mi, 0))
        return -1;
    // Tage seit 1970 (Howard Hinnant, days_from_civil)
    j -= mo <= 2;
    const long long era = (j >= 0 ? j : j - 399) / 400;
    const long long yoe = j - era * 400;
    const long long doy = (153LL * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + ta - 1;
    const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const long long tage = era * 146097 + doe - 719468;
    return tage * 1440 + h * 60 + mi;
}

std::string verbinde(const std::vector<std::string> &l, const char *trenner)
{
    std::string s;
    for (const auto &e : l)
        s += (s.empty() ? "" : trenner) + e;
    return s;
}

std::vector<int> folgefeld(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    if (r.begegnungen)
        return siegerDerBegegnungen(t, r);
    Kreuzauswertung a;
    a.ergebnis = vorrundenergebnis(t, ri);
    std::vector<int> neu = wdsfGesetzteInFolgerunde(t, ri, regeln);
    const auto sterne = sternchenInFolgerunde(t, ri, regeln); // F I 4.2.4, 4.4.4
    neu.insert(neu.end(), sterne.begin(), sterne.end());
    for (int i = 0; i < anzahl && i < static_cast<int>(a.ergebnis.reihenfolge.size()); ++i)
        neu.push_back(r.startnummern[static_cast<size_t>(a.ergebnis.reihenfolge[static_cast<size_t>(i)])]);
    std::sort(neu.begin(), neu.end());
    return neu;
}

// Eigener Ablauf der Regeldatei mit Auswahl über die Mehrheit oder den Kreuzschnitt (kern/formation.h):
// Feld und Zielphasen kommen aus der Engine, nicht aus der Kreuzreihenfolge allein.
bool nachMehrheit(const Turnier &t, int ri, const Regelwerk &regeln) { return kreuzphase(t, ri, regeln) != nullptr; }

// Zielphasen in Tanzfolge: Platzierungen mit den hinteren Plätzen zuerst
// (Kleines Finale vor dem Großen), damit die letzte Runde Platz 1 vergibt.
std::vector<Schrittziel> inTanzfolge(std::vector<Schrittziel> l)
{
    std::stable_sort(l.begin(), l.end(), [](const Schrittziel &a, const Schrittziel &b) { return a.platzVon > b.platzVon; });
    return l;
}

} // namespace ablauf_intern

using namespace ablauf_intern;

int zielgroesseFolgerunde(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    const bool wdsf = nachWdsfPlan(t, regeln);
    // Sternchen (F I 6.5.4.6/6.5.4.7): Tabelle nach allen Paaren im Turnier,
    // Kreuzvorgabe minus die für die übernächste Runde gesetzten Paare.
    const bool sterne = !wdsf && sternchenWirksam(t, regeln);
    // Ab hier zählt, wer wirklich einsteigt, nicht die Freilose ohne Check-in.
    const int gesetzt = wdsf ? static_cast<int>(wdsfGesetzteInFolgerunde(t, 0, regeln).size()) : 0;
    const auto plan = wdsf && !hatEigenenRundenplan(t, regeln)
                               ? wdsfRundenfolge(t, static_cast<int>(t.runden.front().startnummern.size()) + gesetzt, gesetzt, regeln)
                      : wdsf ? rundenplanDesTurniers(t, false, regeln)
                           : schlageRundenfolgeVor(sterne ? sternchenPaareImTurnier(t, true)
                                                          : static_cast<int>(t.runden.front().startnummern.size()),
                                                   false, regeln, t.turnierart);
    // Eine Hoffnungsrunde ist eingeschoben und steht nicht im Plan.
    const auto eingeschoben = std::count_if(t.runden.begin(), t.runden.begin() + ri + 1, [](const Runde &x) { return !x.direktWeiter.empty(); });
    const size_t naechster = static_cast<size_t>(ri) + 1 - static_cast<size_t>(eingeschoben);
    if (sterne && naechster < plan.size() && plan[naechster].art == Rundenart::Zwischenrunde) {
        const int k = kreuzvorgabeOhneGesetzte(
            plan[naechster].kreuze, static_cast<int>(sternchenpaareFuerRunde(t, ri + 3, regeln).size()));
        if (k >= 2 && k < anzahl)
            return k;
    } else if (naechster < plan.size() && plan[naechster].art == Rundenart::Zwischenrunde && plan[naechster].kreuze < anzahl) {
        const int kreuze = plan[naechster].kreuze;
        // Meisterschaften und Cups: Sind durch Gleichstand mehr Paare in der
        // Runde als geplant, steigt die Kreuzzahl, damit mindestens die Hälfte
        // weiterkommt (Competition Management, Fußnote; Rules E.8.1.2). Nicht
        // beim Schnitt ins Finale, nicht bei Ranglistenturnieren und Ten Dance.
        if (wdsf && istWdsfMeisterschaftOderCup(t) && !istTenDance(t) && kreuze > regeln.regeln.runden.endrundePaare)
            return std::max(kreuze, (anzahl + 1) / 2);
        return kreuze;
    }
    // Ohne Plan (mehr Paare als die Tabelle 6.5.4.6 kennt) aufgerundet: 6.5.4.1 verlangt mindestens die Hälfte.
    return std::max(std::min(regeln.regeln.runden.endrundePaare, anzahl - 1), plan.empty() && !wdsf ? (anzahl + 1) / 2 : anzahl / 2);
}

std::vector<int> feldDerFolgerunde(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    return folgtHoffnungsrunde(t, ri) ? uebrigeNachRunde(t, ri) : folgefeld(t, ri, anzahl, regeln);
}

const char *schrittName(Ablaufschritt s)
{
    switch (s) {
    case Ablaufschritt::Pruefung: return SATZTEXT("Prüfung vor dem Start");
    case Ablaufschritt::Checkin: return "Check-in";
    case Ablaufschritt::Rundenermittlung: return "Rundenermittlung";
    case Ablaufschritt::Wertung: return SATZTEXT("Wertungen erfassen");
    case Ablaufschritt::Qualifikation: return "Qualifikation";
    case Ablaufschritt::Endrundenergebnis: return "Endrundenergebnis";
    case Ablaufschritt::Turnierende: return "Turnierende";
    }
    return "";
}

void vermerke(Turnier &t, const std::string &jetzt, const std::string &art, const std::string &text)
{
    t.ablauf.vermerke.push_back({jetzt, art, text});
}

void vermerkeAssistent(Turnier &t, const std::string &jetzt)
{
    vermerke(t, jetzt, "Assistent", satz("Vom KI-Assistenten vorgeschlagen, vom Anwender geprüft und übernommen."));
}

std::vector<int> ungemeldeteAusfaelle(const Veranstaltung &v, const std::string &tag)
{
    std::vector<int> r;
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        const Turnier &t = v.turniere[i];
        if (t.ausEsv && verbandDesTurniers(t) != Verband::TAF && t.ablauf.zustand == Ablaufzustand::Ausgefallen && !t.ablauf.esvErstellt && (tag.empty() || t.datum == tag))
            r.push_back(static_cast<int>(i));
    }
    return r;
}

void beginneTurnier(Turnier &t, const std::string &jetzt)
{
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    if (t.ablauf.beginn.empty() && turnierGewertet(t))
        t.ablauf.beginn = jetzt;
    t.ablauf.schritt = Ablaufschritt::Checkin;
}

void beginneErsteRunde(Turnier &t, const std::string &jetzt)
{
    if (t.ablauf.runde == 0 && t.ablauf.beginn.empty())
        t.ablauf.beginn = jetzt;
}

void beginneMitRunde(Turnier &t, int ri)
{
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen)
        return;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    t.ablauf.runde = ri;
}

void lasseTurnierAusfallen(Turnier &t, const std::string &jetzt, const std::string &grund)
{
    t.ablauf.zustand = Ablaufzustand::Ausgefallen;
    t.ablauf.esvErstellt = false; // die Ausfallmeldung steht noch aus
    vermerke(t, jetzt, "Ausfall", grund.empty() ? satz("Turnier fällt aus.") : satz("Turnier fällt aus: %1", grund));
}

void nimmAusfallZurueck(Turnier &t, const std::string &jetzt, const std::string &grund)
{
    if (t.ablauf.zustand != Ablaufzustand::Ausgefallen)
        return;
    t.ablauf.zustand = t.runden.empty() && t.ablauf.schritt == Ablaufschritt::Pruefung ? Ablaufzustand::NichtBegonnen
                                                                                     : Ablaufzustand::Laeuft;
    t.ablauf.esvErstellt = false; // eine gemeldete Ausfallmeldung ist kein Ergebnis
    vermerke(t, jetzt, "Ausfall", grund.empty() ? satz("Ausfall zurückgenommen.") : satz("Ausfall zurückgenommen: %1", grund));
}

void schliesseTurnierAb(Turnier &t, const std::string &jetzt)
{
    if (t.ablauf.zustand != Ablaufzustand::Abgeschlossen)
        t.dqAufruecken = false;
    if (t.ablauf.ende.empty())
        t.ablauf.ende = jetzt;
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
}

void unterlagenVeraltet(Turnier &t)
{
    t.ablauf.ergebnislisteErstellt = t.ablauf.berichtErstellt = t.ablauf.esvErstellt = t.ablauf.unterschrieben = false;
    t.ablauf.partnerVeraltet = true; // die übrigen Turniere kennt nur setzePartnermerkerZurueck
}

bool ausdruckZaehlt(const Turnier &t)
{
    // „Prüfung“ zählt: Dort stehen ältere Dateien ohne geführten Ablauf und mitgeführte Turniere einer Kombination.
    return t.ablauf.schritt == Ablaufschritt::Pruefung || t.ablauf.schritt >= Ablaufschritt::Endrundenergebnis;
}

std::string wertungsfeld(const Veranstaltung &v, const Turnier &t, const Runde &r, int wr, int tanz, int starter)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    const auto &taenze = effektiveTaenze(t, r);
    const Wertungsrichter *w = wr >= 0 && wr < static_cast<int>(ids.size()) ? findeWertungsrichter(v, ids[static_cast<size_t>(wr)]) : nullptr;
    return satz("%1, %2, Nr. %3", w && !w->kennung.empty() ? w->kennung : wrKennung(wr),
                tanz >= 0 && tanz < static_cast<int>(taenze.size()) ? taenze[static_cast<size_t>(tanz)] : std::string(),
                starter >= 0 && starter < static_cast<int>(r.startnummern.size()) ? r.startnummern[static_cast<size_t>(starter)] : 0);
}

std::string kreuzText(bool kreuz) { return kreuz ? satz("Kreuz") : satz("kein Kreuz"); }

std::string platzwertText(int platz) { return platz < 0 ? "L" : platz == 0 ? satz("leer") : std::to_string(platz); }

void vermerkeKorrektur(Turnier &t, int ri, const std::string &jetzt, const std::string &feld, const std::string &alt,
                       const std::string &neu)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || t.runden[static_cast<size_t>(ri)].beendet.empty() || alt == neu)
        return; // vor dem Rundenende ist es Eingabe, keine Korrektur
    const std::string runde = rundenName(t, ri);
    auto &l = t.ablauf.vermerke;
    // Mehrere Änderungen desselben Felds in einem Zug: ein Vermerk vom ersten auf den letzten Wert.
    const std::string beginn = "Korrektur " + runde + ", " + feld + ": ", pfeil = " → ";
    for (std::size_t i = l.size(); i-- > 0;) {
        if (l[i].art != "Korrektur") {
            // Dazwischen den Zettel eines anderen zur Korrektur geöffnet: gehört zu demselben Zug.
            const std::string geoeffnet = runde + ": Digi-Zettel von ", wer = feld.substr(0, feld.find(','));
            if (l[i].art == "Wertungsgericht" && l[i].text.compare(0, geoeffnet.size(), geoeffnet) == 0
                && l[i].text.compare(geoeffnet.size(), wer.size() + 1, wer + " ") != 0)
                continue;
            break;
        }
        if (l[i].text.compare(0, beginn.size(), beginn) != 0)
            continue;
        const std::size_t p = l[i].text.find(pfeil, beginn.size());
        if (p == std::string::npos)
            break;
        const std::string erster = l[i].text.substr(beginn.size(), p - beginn.size());
        if (erster == neu)
            l.erase(l.begin() + static_cast<std::ptrdiff_t>(i));
        else
            l[i] = {jetzt, "Korrektur", satz("Korrektur %1, %2: %3 → %4", runde, feld, erster, neu)};
        return;
    }
    vermerke(t, jetzt, "Korrektur", satz("Korrektur %1, %2: %3 → %4", runde, feld, alt, neu));
}

bool schliesseTurnierTrotzdemAb(Turnier &t, const std::string &jetzt, const std::string &begruendung,
                                const std::vector<std::string> &offenePunkte)
{
    const auto a = begruendung.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return false;
    const auto e = begruendung.find_last_not_of(" \t\r\n");
    std::string punkte;
    for (const std::string &p : offenePunkte)
        punkte += (punkte.empty() ? "" : "; ") + p;
    // Ein ganzer Satz je Fall: aus Stücken übersetzt bliebe der englische Bericht halb deutsch (R2-WC-5).
    const std::string grund = begruendung.substr(a, e - a + 1);
    const std::string text = offenePunkte.empty()       ? satz("Turnier trotz Hindernis abgeschlossen. Begründung: %1", grund)
                             : offenePunkte.size() == 1 ? satz("Turnier trotz 1 offenem Punkt abgeschlossen (%1). Begründung: %2", punkte, grund)
                                                        : satz("Turnier trotz %1 offener Punkte abgeschlossen (%2). Begründung: %3", offenePunkte.size(), punkte, grund);
    schliesseTurnierAb(t, jetzt);
    vermerke(t, jetzt, "Abschluss", text);
    return true;
}

void oeffneTurnierWieder(Turnier &t, const std::string &jetzt, const std::string &grund)
{
    t.dqAufruecken = false; // ab jetzt gilt die heutige Zählung
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
    unterlagenVeraltet(t);
    vermerke(t, jetzt, "Korrektur", grund.empty() ? satz("Turnier zur Korrektur wieder geöffnet.")
                                                  : satz("Turnier zur Korrektur wieder geöffnet: %1", grund));
}

namespace {

enum class Zaehlung { Zettel, Kreuzsummen, Taenze };

std::string vonText(std::size_t ist, std::size_t soll, Zaehlung was)
{
    switch (was) {
    case Zaehlung::Kreuzsummen: return satz("%1 von %2 Kreuzsummen", ist, soll);
    case Zaehlung::Taenze: return satz("%1 von %2 Tänzen", ist, soll);
    case Zaehlung::Zettel: break;
    }
    return satz("%1 von %2 Zetteln", ist, soll);
}

// Zettelstand einer Runde: erfasste/zugeteilte Wertungsrichter (bzw.
// Kreuzsummen bei Eingabeart::Kreuzsumme, Tänze bei Eingabe nach jedem Tanz). soll == 0: nicht bestimmbar.
void zettelstand(const Turnier &t, const Runde &r, std::size_t &ist, std::size_t &soll, Zaehlung &was)
{
    ist = soll = 0;
    was = Zaehlung::Zettel;
    if (r.eingabeart == Eingabeart::Kreuzsumme && r.maske == Eingabemaske::Summenzettel && istKreuzrunde(r)) {
        const auto &ids = effektiveWertungsrichter(t, r);
        soll = ids.size();
        for (int id : ids)
            ist += summenzettelErfasst(t, r, id);
        return;
    }
    if (r.eingabeart == Eingabeart::Kreuzsumme && istKreuzrunde(r)) {
        was = Zaehlung::Kreuzsummen;
        soll = r.startnummern.size();
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            ist += (i < r.kreuzsummen.size() && r.kreuzsummen[i] >= 0) || feldDurchAusfall(r, 0, static_cast<int>(i));
        return;
    }
    const auto &wr = effektiveWertungsrichter(t, r);
    if ((r.maske == Eingabemaske::Tanz || r.maske == Eingabemaske::TanzOffen) && !wr.empty() && !istAjsRunde(r)) {
        was = Zaehlung::Taenze; // der einzelne Zettel ist erst mit dem letzten Tanz voll
        soll = effektiveTaenze(t, r).size();
        for (std::size_t d = 0; d < soll; ++d) {
            const Zettelzustand z = tanzzustand(t, r, static_cast<int>(d));
            ist += z == Zettelzustand::Fertig || z == Zettelzustand::Abweichend;
        }
        return;
    }
    soll = wr.size();
    for (int id : wr)
        ist += zettelErfasst(t, r, id);
}

// AJS: Tänze mit offenen Zetteln, bei wenigen auch die Wertungsrichter: „Tango (C, F), Slowfox“.
std::string offeneAjsZettel(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto &ids = effektiveWertungsrichter(t, r);
    std::string offen;
    for (std::size_t d = 0; d < taenze.size(); ++d) {
        std::size_t hier = 0, fehlen = 0;
        std::string wer;
        for (std::size_t j = 0; j < ids.size(); ++j) {
            const AjsZettelstand z = ajsZettelstand(t, r, ids[j], static_cast<int>(d));
            hier += z.soll > 0;
            if (z.vollstaendig())
                continue;
            ++fehlen;
            const Wertungsrichter *x = findeWertungsrichter(v, ids[j]);
            wer += (wer.empty() ? "" : ", ") + (x && !x->kennung.empty() ? x->kennung : std::to_string(j + 1));
        }
        if (fehlen > 0)
            offen += (offen.empty() ? "" : ", ") + taenze[d] + (fehlen < hier && fehlen <= 4 ? " (" + wer + ")" : "");
    }
    return offen;
}

} // namespace

std::vector<Starthindernis> starthindernisse(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    std::vector<Starthindernis> l;
    const auto blockiert = [&l](Startthema thema, std::string text) { l.push_back({thema, Hindernisart::Blockiert, std::move(text)}); };
    if (const std::string m = regelwerkFehlt(v, t); !m.empty())
        blockiert(Startthema::Turnierdaten, m);
    // Regel-Engine Schritt 5: nur Abläufe, die startbar und ausführbar sind.
    else if (const std::string sperre = ablaufsperre(t, regelnDesTurniers(v, t)); !sperre.empty())
        blockiert(Startthema::Turnierdaten, sperre);
    if (t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter))
        blockiert(Startthema::Wertungsgericht, satz("Es braucht mindestens drei Wertungsrichter."));
    else if (auto h = wrZahlHindernis(v, t, k); h && h->thema == Startthema::Wertungsgericht)
        l.push_back(std::move(*h));
    if (t.taenze.empty())
        blockiert(Startthema::Taenze, satz("Keine Tänze festgelegt."));
    if (static_cast<int>(nummernErsteRunde(t, false).size()) < mindestpaareAmTurniertag(t, regelnDesTurniers(v, t)))
        blockiert(Startthema::Meldungen, satz("Weniger als zwei gemeldete Paare."));
    if (const std::string m = kombinationshindernis(v, t); !m.empty()) // F I 6.2.6/6.2.7
        blockiert(Startthema::Kombination, m);
    if (auto h = wrZahlHindernis(v, t, k); h && h->thema == Startthema::Genehmigung)
        l.push_back(std::move(*h));
    // Eingabe auf dieser Seite, kein Fehler: zuletzt, damit echte Fehler vorgehen.
    const bool wdsf = verbandDesTurniers(t) == Verband::WDSF; // dort leitet die Chairperson, einen Turnierleiter gibt es nicht
    if (const int id = wdsf ? t.rollen.chairmanId : t.rollen.turnierleiterId; !id || !findeFunktionaer(v, id))
        l.push_back({Startthema::Turnierleitung, Hindernisart::Wartet,
                     wdsf                                           ? satz("Keine Chairperson benannt.")
                     : verbandDesTurniers(t) == Verband::TAF ? satz("Kein Supervisor benannt.")
                                                                    : satz("Kein Turnierleiter benannt.")});
    return l;
}

// Nur, solange noch getanzt wird: Ist die Runde gewertet oder ohne Check-in nachgetragen, lässt sich die Losung nicht mehr nachholen.
static bool losungFehlt(const Turnier &t, const Runde &r)
{
    return !hatAuslosung(r) && !rundeGewertet(r) && !rundenOhneCheckin(t);
}

static bool gruppenUngelost(const Runde &r)
{
    return !r.wrGruppen.empty()
           && std::all_of(r.wrGruppen.begin(), r.wrGruppen.end(), [](const Wrgruppe &g) { return g.wertungsrichterIds.empty(); });
}

// Welche Losung der Runde aussteht, als Satz; leer = keine nötig oder alles gelost.
static std::string ausstehendeLosung(const Turnier &t, const Runde &r)
{
    if (!hatAuslosung(r)) {
        if (istKreuzrunde(r))
            return satz("Es liegt keine Auslosung vor.");
        if (r.einzelvortrag)
            return satz("Die Startfolge ist noch nicht gelost.");
        if (hatSolotaenze(t, r))
            return satz("Die Startfolge der Solotänze ist noch nicht gelost.");
        if (istDuellfinale(r))
            return satz("Die Duelle sind noch nicht gelost.");
    }
    return gruppenUngelost(r) ? satz("Die WR-Gruppen sind noch nicht gelost.") : std::string();
}

std::string losungOhneCheckinOffen(const Turnier &t, const Runde &r)
{
    return rundenOhneCheckin(t) && !rundeGewertet(r) ? ausstehendeLosung(t, r) : std::string();
}

Hindernis weiterHindernis(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    Hindernis h;
    // Solange nichts gewertet ist, lässt sich das Gericht noch ergänzen; danach hält es nicht mehr auf.
    const auto zuWenigeVorErsterWertung = [&t] {
        return !wertungsgerichtGesperrt(t) && t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter);
    };
    auto wartet = [&h](std::string text) {
        h.art = Hindernisart::Wartet;
        h.text = std::move(text);
        if (h.rest.empty())
            h.rest = h.text;
        return h;
    };
    auto blockiert = [&h](std::string text) {
        h.art = Hindernisart::Blockiert;
        h.text = std::move(text);
        if (h.rest.empty())
            h.rest = h.text;
        return h;
    };
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen)
        return blockiert(satz("Das Turnier fällt aus."));
    // Kombiniertes Turnier (TSO F I 6.1): getanzt wird nur im führenden Turnier.
    if (const Turnier *f = fuehrendesTurnier(v, t))
        return blockiert(
            satz("Mit „%1“ kombiniert: gemeinsam getanzt wird dort, die Plätze kommen aus dem Teilergebnis.", f->titel));
    const int ri = t.ablauf.runde;
    const Runde *r = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<size_t>(ri)] : nullptr;
    switch (t.ablauf.schritt) {
    case Ablaufschritt::Pruefung: {
        if (const auto l = starthindernisse(v, t, k); !l.empty())
            return l.front().art == Hindernisart::Wartet ? wartet(l.front().text) : blockiert(l.front().text);
        switch (verbandDesTurniers(t)) {
        case Verband::DTV: h.stand = satz("Wertungsrichter, Tänze und Turnierleiter sind festgelegt"); break;
        case Verband::WDSF: h.stand = satz("Wertungsrichter, Tänze und Chairperson sind festgelegt"); break;
        case Verband::TAF: h.stand = satz("Wertungsrichter, Tänze und Supervisor sind festgelegt"); break;
        }
        return h;
    }
    case Ablaufschritt::Checkin: {
        std::size_t gemeldet = 0, anwesend = 0;
        for (const Meldung &m : t.meldungen)
            if (startet(m)) {
                ++gemeldet;
                anwesend += m.anwesenheit == Anwesenheit::Anwesend;
            }
        h.stand = satz("%1 von %2 Paaren anwesend", anwesend, gemeldet);
        h.einheit = Hindernis::Einheit::Paare;
        h.ist = anwesend;
        h.soll = gemeldet;
        const int mindestens = mindestpaareAmTurniertag(t, regelnDesTurniers(v, t));
        if (static_cast<int>(nummernErsteRunde(t, false).size()) < mindestens)
            return blockiert(satz("Weniger als zwei gemeldete Paare."));
        if (const auto w = wrZahlHindernis(v, t, k)) // nach der Prüfung geändert
            return blockiert(w->text);
        if (!rundenOhneCheckin(t) && static_cast<int>(nummernErsteRunde(t, annahmen().nurAnwesendeInErsteRunde).size()) < mindestens) {
            if (mindestens == 1)
                return wartet(satz("%1 – mindestens ein anwesendes Paar nötig.", h.stand));
            h.rest = satz("Mindestens zwei anwesende Paare nötig.");
            return wartet(satz("%1 – mindestens zwei anwesende Paare nötig.", h.stand));
        }
        if (const int offen = offeneAnwesenheiten(t, regelnDesTurniers(v, t)); offen > 0) {
            h.stand = satz("%1 von %2 Paaren anwesend, %3 offen", anwesend, gemeldet, offen);
            h.rest = satz("Noch %1 offen", offen);
        }
        // Aus einer älteren Datei. Hält nicht auf, legeErsteRundeMitDialogAn fragt: Übernehmen kann nur der Hauptrechner, und
        // der ist vielleicht nicht erreichbar.
        if (const int n = t.runden.empty() ? offeneMeldungenImPartner(v, t) : 0) {
            const std::string steht = n == 1 ? satz("Meldung steht") : satz("Meldungen stehen");
            h.stand = satz("%1; %2 %3 noch im Partnerturnier", h.stand, n, steht);
            h.rest = h.stand;
        }
        return h;
    }
    case Ablaufschritt::Rundenermittlung:
        if (!r)
            return blockiert(satz("Die Runde ist noch nicht angelegt."));
        if (zuWenigeVorErsterWertung())
            return blockiert(satz("Es braucht mindestens drei Wertungsrichter."));
        if (effektiveTaenze(t, *r).empty())
            return blockiert(satz("Die Runde hat keine Tänze."));
        if (effektiveWertungsrichter(t, *r).empty())
            return blockiert(satz("Die Runde hat keine Wertungsrichter."));
        // Zugeloste Partner: ohne passende Losung geht es nicht in die Wertung. Ist auf einer der Seiten schon
        // gewertet, lässt sich nicht mehr neu losen; dann hält es nicht auf.
        if (const Regelwerk &regeln = regelnDesTurniers(v, t); mitPartnerlosung(t, regeln)) {
            const int ti = static_cast<int>(std::find_if(v.turniere.begin(), v.turniere.end(), [&t](const Turnier &x) { return x.id == t.id; }) - v.turniere.begin());
            if (!partnerrundeGewertet(v, ti, ri, regeln)) {
                if (r->partner.empty())
                    return wartet(satz("Die Partner sind noch nicht gelost."));
                if (!partnerlosungPasst(v, ti, ri, regeln))
                    return blockiert(satz("Die Partner passen nicht mehr zu den Antretenden, bitte neu losen."));
            }
        }
        if (istKreuzrunde(*r)) {
            if (r->zuQualifizieren <= 0)
                return wartet(satz("Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht."));
            if (r->zuQualifizieren >= static_cast<int>(r->startnummern.size()))
                return blockiert(satz("Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht."));
            if (losungFehlt(t, *r))
                return wartet(ausstehendeLosung(t, *r));
            if (hatAuslosung(*r) && !auslosungPasst(t, *r))
                return blockiert(satz("Die Auslosung passt nicht zum Starterfeld."));
        } else if (r->einzelvortrag) {
            // Vorträge: die Startfolge wird auch in Platzierungsrunden gelost.
            if (losungFehlt(t, *r))
                return wartet(ausstehendeLosung(t, *r));
            if (hatAuslosung(*r) && !auslosungPasst(t, *r))
                return blockiert(satz("Die Startfolge passt nicht zum Starterfeld."));
        } else if (hatSolotaenze(t, *r)) {
            // Finale mit Solotänzen: je Solotanz eine geloste Startfolge.
            if (losungFehlt(t, *r))
                return wartet(ausstehendeLosung(t, *r));
            if (hatAuslosung(*r) && !solofolgenGelost(t, *r))
                return blockiert(satz("Die Startfolge der Solotänze passt nicht zum Starterfeld."));
        } else if (istDuellfinale(*r)) {
            if (losungFehlt(t, *r))
                return wartet(ausstehendeLosung(t, *r));
            if (hatAuslosung(*r) && !duelleGelost(t, *r))
                return blockiert(satz("Die Auslosung der Duelle passt nicht zum Starterfeld."));
        }
        if (const std::string m = wrGruppenHindernis(t, *r); !m.empty() && !(gruppenUngelost(*r) && rundenOhneCheckin(t))) // bei Gleichstand nennt das Ergebnis sie als Hinweis
            return wartet(m);
        h.stand = hatAuslosung(*r)       ? (r->einzelvortrag         ? satz("Startfolge liegt vor")
                                            : hatSolotaenze(t, *r) ? satz("Startfolge der Solotänze liegt vor")
                                                                   : satz("Auslosung liegt vor"))
                  : istAuswahlrunde(*r) || !ausstehendeLosung(t, *r).empty() ? satz("Noch nicht ausgelost")
                                        : satz("Keine Auslosung nötig");
        return h;
    case Ablaufschritt::Wertung: {
        if (!r)
            return blockiert(satz("Die Runde ist noch nicht angelegt."));
        if (zuWenigeVorErsterWertung())
            return blockiert(satz("Es braucht mindestens drei Wertungsrichter."));
        std::size_t ist = 0, soll = 0;
        Zaehlung was = Zaehlung::Zettel;
        zettelstand(t, *r, ist, soll, was);
        if (soll > 0 && (istKreuzrunde(*r) || erfassungsart(*r) == Erfassungsart::Plaetze || r->zettelstandBekannt || !r->erfassteZettel.empty()))
            h.stand = satz("%1 erfasst", vonText(ist, soll, was));
        auto zeigeZahl = [&] {
            h.einheit = was == Zaehlung::Kreuzsummen ? Hindernis::Einheit::Kreuzsummen
                        : was == Zaehlung::Taenze    ? Hindernis::Einheit::Taenze
                                                     : Hindernis::Einheit::Zettel;
            h.ist = ist;
            h.soll = soll;
        };
        if (!h.stand.empty())
            zeigeZahl();
        auto zettelOffen = [&] {
            zeigeZahl();
            h.rest = satz("Noch %1 offen", soll - ist);
            return satz("%1 erfasst – %2 %3 noch.", vonText(ist, soll, was), soll - ist,
                        (soll - ist == 1 ? satz("fehlt") : satz("fehlen")));
        };
        if (istKreuzrunde(*r)) {
            if (kreuzeOhneZettelstand(t, ri)) {
                h.stand.clear();
                h.soll = 0;
                return h;
            }
            if (r->startnummern.empty())
                return blockiert(satz("Die Runde hat keine Paare."));
            if (soll == 0)
                return blockiert(satz("Der Runde sind keine Wertungsrichter zugeteilt."));
            if (const std::string offen = kreuzrundeUnvollstaendig(t, *r); !offen.empty()) {
                if (was == Zaehlung::Kreuzsummen || ist >= soll)
                    return wartet(offen);
                return wartet(zettelOffen());
            }
            if (r->eingabeart == Eingabeart::Kreuzsumme && was == Zaehlung::Zettel && ist < soll) // falsche Summe, nicht bestätigt (G-A14)
                return wartet(zettelOffen());
            if (r->eingabeart == Eingabeart::Einzelkreuze) {
                const auto &ids = effektiveWertungsrichter(t, *r);
                auto ab = std::count_if(ids.begin(), ids.end(),
                                        [&](int id) { return zettelzustand(t, *r, id) == Zettelzustand::Abweichend; });
                if (was == Zaehlung::Taenze) {
                    ab = 0;
                    for (std::size_t d = 0; d < soll; ++d)
                        ab += tanzzustand(t, *r, static_cast<int>(d)) == Zettelzustand::Abweichend;
                }
                if (ab > 0) {
                    h.stand = satz("%1 · %2 davon mit abweichender Kreuzzahl", h.stand, ab);
                    h.rest = satz("%1 davon mit abweichender Kreuzzahl", ab);
                }
            }
            return h;
        }
        const Endrundenauswertung e = werteEndrundeImTurnier(t, *r);
        if (istAjsRunde(*r)) { // auch Zwischenrunden
            const AjsZettelstand z = ajsZettelstandDerRunde(t, *r);
            ist = static_cast<std::size_t>(z.ist);
            soll = static_cast<std::size_t>(z.soll);
            zeigeZahl();
            if (e.auswertbar) {
                h.stand = satz("%1 erfasst", vonText(ist, soll, Zaehlung::Zettel));
                return h;
            }
            h.stand.clear(); // steht im Grund
            if (!e.vollstaendig) {
                if (const auto maengel = pruefeAjsFestlegung(t, *r); !maengel.empty())
                    return wartet(satz("AJS-Festlegung unvollständig: %1", maengel.front()));
                h.rest = satz("Offen: %1.", offeneAjsZettel(v, t, *r));
                return wartet(satz("%1: %2 erfasst. Offen: %3.", rundenName(t, ri), vonText(ist, soll, Zaehlung::Zettel), offeneAjsZettel(v, t, *r)));
            }
            if (const std::string m = zettelmaengelText(v, t, *r); !m.empty())
                return blockiert(m); // mit der Kennung des Wertungsrichters
            return blockiert(e.fehler.empty() ? satz("%1: Wertungen unvollständig", rundenName(t, ri)) : e.fehler.front());
        }
        if (e.auswertbar)
            return h;
        // Doppelte oder fehlende Plätze gleich nennen, nicht erst nach dem letzten Zettel.
        if (const std::string m = zettelmaengelText(v, t, *r); !m.empty()) {
            const std::string text = satz("%1 erfasst. %2.", vonText(ist, soll, was), m);
            zeigeZahl();
            h.rest = m;
            return e.vollstaendig ? blockiert(text) : wartet(text);
        }
        if (!e.vollstaendig && erfassungsart(*r) == Erfassungsart::Plaetze && ist < soll)
            return wartet(zettelOffen());
        if (!e.vollstaendig)
            return wartet(satz("Die Wertungen der Endrunde sind unvollständig."));
        return blockiert(e.fehler.empty() ? satz("Die Endrunde ist nicht auswertbar.") : e.fehler.front());
    }
    case Ablaufschritt::Qualifikation: {
        if (!r || !istKreuzrunde(*r))
            return blockiert(satz("Keine Kreuzrunde."));
        if (folgtHoffnungsrunde(t, ri)) { // die Entscheidung steht in der Hoffnungsrunde
            h.stand = satz("%1 direkt weiter, %2 in der Hoffnungsrunde", direktQualifizierte(t, ri + 1).size(),
                           t.runden[static_cast<size_t>(ri) + 1].startnummern.size());
            return h;
        }
        if (r->schnitt < mindestschnitt(t, *r))
            return wartet(r->direktWeiter.empty() ? satz("Die Paarzahl der nächsten Runde ist nicht gewählt.")
                                                  : satz("Die Zahl der Aufsteiger ist nicht gewählt."));
        const Schnittanalyse a = schnittanalyse(t, ri, regelnDesTurniers(v, t));
        const Kreuzauswertung ka = werteKreuzrunde(t, ri, regelnDesTurniers(v, t));
        const auto &mog = a.basis.moeglicheSchnitte.empty() || !nachMehrheit(t, ri, regelnDesTurniers(v, t))
                              ? ka.ergebnis.moeglicheSchnitte
                              : a.basis.moeglicheSchnitte;
        if (std::find(mog.begin(), mog.end(), r->schnitt) == mog.end()) {
            std::string andere; // Ausweg nennen: die nächste mögliche Zahl darüber, sonst die darunter
            for (const Schnittoption &o : a.optionen)
                if (o.zulaessigkeit != Zulaessigkeit::Unzulaessig) {
                    andere = std::to_string(o.paare);
                    if (o.paare > r->schnitt)
                        break;
                }
            return blockiert(andere.empty() ? satz("%1 Paare sind wegen Kreuzgleichheit nicht möglich.", r->schnitt)
                                            : satz("%1 Paare sind wegen Kreuzgleichheit nicht möglich. Unter „Nächste Runde“ eine andere Zahl wählen, zum Beispiel %2.",
                                                   r->schnitt, andere));
        }
        const int o = schnittoption(a, r->schnitt);
        bool zulaessig = false;
        for (const auto &opt : a.optionen)
            if (opt.paare == r->schnitt && opt.zulaessigkeit != Zulaessigkeit::Unzulaessig)
                zulaessig = true;
        if (o < 0 || !zulaessig) {
            std::vector<std::string> erlaubt;
            for (const auto &opt : a.optionen)
                if (const std::string n = std::to_string(opt.paare); opt.zulaessigkeit != Zulaessigkeit::Unzulaessig
                                                                    && std::find(erlaubt.begin(), erlaubt.end(), n) == erlaubt.end())
                    erlaubt.push_back(n);
            return blockiert(erlaubt.empty() ? satz("Diese Paarzahl ist nach dem Regelwerk nicht zulässig.")
                                             : satz("Diese Paarzahl ist nach dem Regelwerk nicht zulässig. Zulässig: %1.", verbinde(erlaubt, ", ")));
        }
        // Regel-Engine Schritt 5: der Ablauf muss nach dieser Runde eine Phase vorsehen.
        {
            Schrittanfrage anfrage;
            anfrage.runde = ri;
            anfrage.paare = r->schnitt;
            if (const Engineschritt s = naechsterSchritt(t, regelnDesTurniers(v, t), anfrage); s.art == Schrittart::Fehler)
                return blockiert(s.fehler);
        }
        if (schnittBrauchtBegruendung(a, r->schnitt) && r->schnittBegruendung.empty())
            return wartet(satz("Die Entscheidung braucht eine Begründung für den Turnierbericht."));
        h.stand = r->direktWeiter.empty() ? satz("%1 Paare kommen weiter", r->schnitt)
                                          : satz("%1 Aufsteiger, dazu %2 direkt Qualifizierte", r->schnitt, direktQualifizierte(t, ri).size());
        return h;
    }
    case Ablaufschritt::Endrundenergebnis:
        if (!r || istKreuzrunde(*r))
            return blockiert(satz("Keine Endrunde."));
        if (!werteEndrundeImTurnier(t, *r).auswertbar)
            return blockiert(satz("Die Endrunde ist nicht auswertbar."));
        // Über einen Gleichstand, den eine Stichrunde lösen kann, entscheidet jemand, bevor es weitergeht.
        if (const Stichrundenanlass a = stichrundeUmPlatzEins(t, regelnDesTurniers(v, t)); a.siegerDisqualifiziert)
            return wartet(satz("Der Sieger ist disqualifiziert: Redance um Platz 1 noch nicht angesetzt."));
        else if (a.moeglich && !bleibtGeteilt(t, a))
            return wartet(satz("Platz %1 ist geteilt: Stichrunde noch nicht entschieden.", a.platz.von));
        else
            for (const Stichrunde &s : t.stichrunden) {
                if (s.zweck == Stichrundenzweck::Meisterschaft) { // F I 6.5.6: Wer berechtigt ist, muss zum Ergebnis passen
                    if (stichrundeUeberholt(t, s))
                        return wartet(stichrundeUnvollstaendig(t, s, regelnDesTurniers(v, t)));
                    continue;
                }
                if (stichrundeUeberholt(t, s)) {
                    if (s.zweck == Stichrundenzweck::Relegation)
                        return wartet(stichrundeUnvollstaendig(t, s, regelnDesTurniers(v, t)));
                    if (stichrundeUmPlatzEinsOffen(t))
                        return wartet(s.zweck == Stichrundenzweck::Qualifikation ? stichrundeUnvollstaendig(t, s, regelnDesTurniers(v, t)) : a.grund);
                } else if (!werteStichrundeImTurnier(t, s, regelnDesTurniers(v, t)).auswertbar) {
                    return wartet(satz("Die Stichrunde ist noch nicht gewertet."));
                }
            }
        if (const Stichrundenanlass a = stichrundeZurMeisterschaft(t, regelnDesTurniers(v, t));
            a.moeglich && a.zweck == Stichrundenzweck::Relegation) // TSO I 21.3, 24.5, 25.5
            return wartet(satz("Die Relegation ist nicht eindeutig: Platzierungsrunde noch nicht angesetzt."));
        else if (a.moeglich && a.zweck == Stichrundenzweck::Qualifikation) // TSO I 21.3
            return wartet(satz("Die Qualifikation ist nicht eindeutig: Platzierungsrunde um Platz %1 noch nicht angesetzt.", platzText(a.platz)));
        h.stand = satz("Das Ergebnis liegt vor");
        return h;
    case Ablaufschritt::Turnierende: {
        if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
            return blockiert(satz("Das Turnier ist abgeschlossen."));
        // B19: Fehlende Unterlagen sind normale Restarbeit (Wartet); nur Fehler wie
        // im Wertungsgericht oder bei den Eingaben sperren (Blockiert).
        const auto offen = offeneAbschlusspunkte(abschlusslageImTurnier(v, t, k.abschluss));
        h.stand = offen.empty()
                      ? satz("Alle Punkte vor dem Abschluss erledigt")
                      : satz("%1 %2 vor dem Abschluss offen", offen.size(), (offen.size() == 1 ? satz("Punkt") : satz("Punkte")));
        if (offen.empty())
            return h;
        const auto fehler = std::count_if(offen.begin(), offen.end(), [](const Abschlusspunkt &p) { return p.fehler; });
        if (fehler > 0)
            return blockiert(
                std::any_of(offen.begin(), offen.end(), [](const Abschlusspunkt &p) { return p.fehler && p.korrigierbar; })
                    ? satz("%1, davon %2 Fehler – erst korrigieren.", h.stand, fehler)
                    : satz("%1, davon %2 Fehler (nicht mehr korrigierbar).", h.stand, fehler));
        return wartet(h.stand);
    }
    }
    return h;
}

std::string weiterGesperrt(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    return weiterHindernis(v, t, k).text;
}

bool rundenOhneCheckin(const Turnier &t)
{
    return !t.runden.empty() && std::none_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) {
        return startet(m) && m.anwesenheit != Anwesenheit::Offen;
    });
}

bool begrenzeSchritt(Turnier &t)
{
    const Turnierablauf vorher = t.ablauf;
    auto &a = t.ablauf;
    const int n = static_cast<int>(t.runden.size());
    if (a.zustand == Ablaufzustand::Unbestimmt && n > 0 && a.runde < 0 && a.schritt <= Ablaufschritt::Checkin) {
        // Datei aus der Zeit vor dem geführten Ablauf: an der letzten Runde weitermachen. Nur beim ersten Mal
        // (runde < 0): Wer danach mit „Zurück“ zum Check-in geht, bleibt dort.
        a.runde = n - 1;
        a.schritt = Ablaufschritt::Wertung;
    }
    if (a.schritt >= Ablaufschritt::Rundenermittlung) {
        if (n == 0) {
            a.schritt = Ablaufschritt::Checkin;
            a.runde = -1;
        } else {
            a.runde = std::clamp(a.runde, 0, n - 1);
            const bool kreuz = istKreuzrunde(t.runden[static_cast<size_t>(a.runde)]);
            if (kreuz && a.schritt >= Ablaufschritt::Endrundenergebnis)
                a.schritt = Ablaufschritt::Wertung;
            if (!kreuz && a.schritt == Ablaufschritt::Qualifikation)
                a.schritt = Ablaufschritt::Wertung;
        }
    } else if (a.runde >= n) {
        a.runde = n - 1;
    }
    return a.schritt != vorher.schritt || a.runde != vorher.runde;
}

namespace {

// Folgt auf die Platzierungsrunde `ri` eine weitere aus demselben Übergang
// (Großes Finale nach dem Kleinen)? Nur Runden mit Platzvorgabe des Ablaufs;
// Altdateien mit zwei Endrunden bleiben unberührt.
bool weitereplatzierung(const Turnier &t, int ri)
{
    const int n = static_cast<int>(t.runden.size());
    if (ri < 0 || ri + 1 >= n)
        return false;
    const Runde &a = t.runden[static_cast<size_t>(ri)], &b = t.runden[static_cast<size_t>(ri) + 1];
    return istPlatzierungsrunde(a) && istPlatzierungsrunde(b) && !a.plaetze.leer() && !b.plaetze.leer();
}

} // namespace

void schrittWeiter(Turnier &t)
{
    auto &a = t.ablauf;
    // Runden ohne „Turnier beginnen“ (ältere Dateien): Wer im Ablauf weitergeht, führt das Turnier; fertig ist es erst mit dem Turnierende.
    if (!t.runden.empty() && (a.zustand == Ablaufzustand::Unbestimmt || a.zustand == Ablaufzustand::NichtBegonnen))
        a.zustand = Ablaufzustand::Laeuft;
    const int n = static_cast<int>(t.runden.size());
    const bool kreuz = a.runde >= 0 && a.runde < n && istKreuzrunde(t.runden[static_cast<size_t>(a.runde)]);
    switch (a.schritt) {
    case Ablaufschritt::Pruefung: a.schritt = Ablaufschritt::Checkin; break;
    case Ablaufschritt::Checkin:
        a.schritt = Ablaufschritt::Rundenermittlung;
        a.runde = 0;
        break;
    case Ablaufschritt::Rundenermittlung: a.schritt = Ablaufschritt::Wertung; break;
    case Ablaufschritt::Wertung:
        a.schritt = kreuz ? Ablaufschritt::Qualifikation : Ablaufschritt::Endrundenergebnis;
        break;
    case Ablaufschritt::Qualifikation:
        a.schritt = Ablaufschritt::Rundenermittlung;
        a.runde = std::min(a.runde + 1, std::max(n - 1, 0));
        break;
    case Ablaufschritt::Endrundenergebnis:
        if (weitereplatzierung(t, a.runde)) {
            a.runde += 1;
            a.schritt = Ablaufschritt::Rundenermittlung;
        } else {
            a.schritt = Ablaufschritt::Turnierende;
        }
        break;
    case Ablaufschritt::Turnierende: break;
    }
}

void schrittZurueck(Turnier &t)
{
    auto &a = t.ablauf;
    // Abgeschlossen: kein Weg zurück in die Erfassung; Korrekturen nur nach oeffneTurnierWieder (mit Vermerk).
    if (a.zustand == Ablaufzustand::Abgeschlossen)
        return;
    switch (a.schritt) {
    case Ablaufschritt::Pruefung: break;
    case Ablaufschritt::Checkin:
        a.schritt = Ablaufschritt::Pruefung;
        // Fehlstart: Ohne Runde ist nichts getanzt, das Turnier gilt wieder als nicht begonnen.
        if (t.runden.empty() && a.zustand == Ablaufzustand::Laeuft) {
            a.zustand = Ablaufzustand::NichtBegonnen;
            a.beginn.clear();
        }
        break;
    case Ablaufschritt::Rundenermittlung:
        if (a.runde <= 0) {
            a.schritt = Ablaufschritt::Checkin;
        } else {
            a.runde -= 1;
            a.schritt = weitereplatzierung(t, a.runde) ? Ablaufschritt::Endrundenergebnis : Ablaufschritt::Qualifikation;
        }
        break;
    case Ablaufschritt::Wertung: a.schritt = Ablaufschritt::Rundenermittlung; break;
    case Ablaufschritt::Qualifikation: a.schritt = Ablaufschritt::Wertung; break;
    case Ablaufschritt::Endrundenergebnis:
        a.schritt = Ablaufschritt::Wertung;
        unterlagenVeraltet(t);
        break;
    case Ablaufschritt::Turnierende: a.schritt = Ablaufschritt::Endrundenergebnis; break;
    }
}

int stornoAb(const Turnier &t)
{
    const int ri = t.ablauf.runde;
    if (t.ablauf.zustand != Ablaufzustand::Laeuft || t.ablauf.schritt < Ablaufschritt::Rundenermittlung
        || t.ablauf.schritt > Ablaufschritt::Endrundenergebnis || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return -1;
    if (ri == 0)
        return 0;
    const int aus = t.runden[static_cast<std::size_t>(ri)].feldAus.runde;
    return (aus >= 0 && aus < ri ? aus : ri - 1) + 1;
}

// Löscht die Runden ab `ab`; das Turnier steht danach wieder vor der Wahl davor.
void ablauf_intern::loescheRundenAb(Turnier &t, int ab, const std::string &jetzt)
{
    std::string namen;
    int wertungen = 0;
    for (int i = ab; i < static_cast<int>(t.runden.size()); ++i) {
        namen += (namen.empty() ? "" : ", ") + rundenName(t, i);
        wertungen += erfassteWertungen(t.runden[static_cast<std::size_t>(i)]);
    }
    // Ein Fehlgriff ohne Wertungen gehört nicht in den Turnierbericht.
    if (wertungen > 0)
        vermerke(t, jetzt, "Korrektur", satz("Storniert: %1 (%2 erfasste Wertungen gelöscht).", namen, wertungen));
    std::erase_if(t.stichrunden, [ab](const Stichrunde &s) { return s.nachRunde >= ab; });
    if (ab > 0 && (folgtHoffnungsrunde(t, ab - 1) || folgtKleinesFinale(t, ab - 1))) { // die Zahl der direkt Qualifizierten gilt nur mit ihr
        t.runden[static_cast<std::size_t>(ab) - 1].schnitt = 0;
        t.runden[static_cast<std::size_t>(ab) - 1].schnittVorschlag = 0;
        t.runden[static_cast<std::size_t>(ab) - 1].schnittBegruendung.clear();
    }
    t.runden.erase(t.runden.begin() + ab, t.runden.end());
    unterlagenVeraltet(t);
    if (ab == 0) {
        if (wertungen == 0)
            t.ablauf.beginn.clear(); // nichts getanzt: Beginn mit der neuen ersten Runde
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Checkin;
        return;
    }
    Runde &davor = t.runden.back();
    t.ablauf.runde = ab - 1;
    t.ablauf.schritt = istKreuzrunde(davor) ? Ablaufschritt::Qualifikation : Ablaufschritt::Wertung;
}

bool storniereRunde(Turnier &t, const std::string &jetzt)
{
    const int ab = stornoAb(t);
    if (ab < 0)
        return false;
    loescheRundenAb(t, ab, jetzt);
    return true;
}

bool nimmHoffnungsrundeZurueck(Turnier &t, int ri, const std::string &jetzt)
{
    if (!folgtHoffnungsrunde(t, ri) || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return false;
    loescheRundenAb(t, ri + 1, jetzt);
    return true;
}

int minutenSeitRundenende(const Turnier &t, int ri, const std::string &jetzt)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return -1;
    const long long ende = minutenAus(t.runden[static_cast<size_t>(ri)].beendet);
    const long long nun = minutenAus(jetzt);
    if (ende < 0 || nun < 0 || nun < ende)
        return -1;
    return static_cast<int>(nun - ende);
}

void setzeZettelErfasst(Runde &r, int wertungsrichterId, bool erfasst)
{
    std::erase_if(r.erfassteTanzzettel, [&](const Tanzzettel &x) { return x.wertungsrichterId == wertungsrichterId; });
    std::erase(r.digitalAbgegeben, wertungsrichterId); // setzt nur trageBogenEin
    auto &z = r.erfassteZettel;
    const auto it = std::find(z.begin(), z.end(), wertungsrichterId);
    if (erfasst || it != z.end())
        r.zettelstandBekannt = true; // zurückgenommene Zettel fehlen dann wirklich (kreuzeOhneZettelstand)
    if (erfasst && it == z.end())
        z.push_back(wertungsrichterId);
    else if (!erfasst && it != z.end())
        z.erase(it);
}

} // namespace tz

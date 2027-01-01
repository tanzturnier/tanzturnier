#include "kern/ablauf.h"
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

namespace {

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

// „14:05“ aus Minuten seit 1970 (minutenAus).
std::string uhrzeitAus(long long minuten)
{
    const auto zwei = [](long long x) { return (x < 10 ? "0" : "") + std::to_string(x); };
    return zwei(minuten / 60 % 24) + ":" + zwei(minuten % 60);
}

std::string verbinde(const std::vector<std::string> &l, const char *trenner)
{
    std::string s;
    for (const auto &e : l)
        s += (s.empty() ? "" : trenner) + e;
    return s;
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

// F I 6.6, C 16.3.4: Ein Paar, das in einem Turnier als mittanzender Sieger
// oder Aufsteiger startet, steht am selben Tag in derselben Startgruppe und Turnierart
// nicht mehr in einem noch nicht begonnenen Turnier der niedrigeren Klasse. Nur Hinweis:
// aus dem Turnier nehmen entscheidet der Turnierleiter (Annahme, siehe docs/tso-2027-abgleich.md).
std::vector<std::string> sonderstartDoppelmeldungen(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::string> h;
    auto gleicheReihe = [&](const Turnier &u) {
        return u.id != t.id && u.startgruppe == t.startgruppe && u.turnierart == t.turnierart
               && u.datum.size() >= 10 && t.datum.size() >= 10 && u.datum.compare(0, 10, t.datum, 0, 10) == 0;
    };
    auto nr = [](const Meldung &m) { return std::to_string(m.startnummer); };
    for (const Meldung &m : t.meldungen) {
        if (!startet(m))
            continue;
        for (const Turnier &u : v.turniere) {
            if (!gleicheReihe(u))
                continue;
            const Meldung *o = meldungVon(u, m.starterId);
            if (!o || !startet(*o))
                continue;
            const int rt = klassenrang(t.startklasse), ru = klassenrang(u.startklasse);
            if (rt < 0 || ru < 0 || rt == ru)
                continue;
            if (m.sonderstart != Sonderstart::Keine && o->sonderstart == Sonderstart::Keine && ru < rt
                && nochNichtGestartet(u))
                h.push_back(satz("Nr. %1 startet hier als %2 und steht noch im Turnier der niedrigeren Klasse %3 (Nr. %4): dort "
                                 "aus dem Turnier nehmen (TSO F I 6.6).",
                                 nr(m), (m.sonderstart == Sonderstart::Aufsteiger ? "Aufsteiger" : satz("mittanzender Sieger")),
                                 u.startklasse, nr(*o)));
            if (o->sonderstart != Sonderstart::Keine && m.sonderstart == Sonderstart::Keine && rt < ru
                && nochNichtGestartet(t))
                h.push_back(satz(
                    "Nr. %1 ist im Turnier der höheren Klasse %2 als %3 gemeldet: hier aus dem Turnier nehmen (TSO F I 6.6).",
                    nr(m), u.startklasse,
                    (o->sonderstart == Sonderstart::Aufsteiger ? "Aufsteiger" : satz("mittanzender Sieger"))));
        }
    }
    return h;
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

} // namespace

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

static std::vector<int> uebrigeNachRunde(const Turnier &t, int ri);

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

std::vector<int> nummernErsteRunde(const Turnier &t, bool nurAnwesende)
{
    std::vector<int> n;
    for (const Meldung &m : t.meldungen) {
        if (!startet(m))
            continue;
        if (nurAnwesende && m.anwesenheit != Anwesenheit::Anwesend)
            continue;
        n.push_back(m.startnummer);
    }
    std::sort(n.begin(), n.end());
    return n;
}

std::vector<int> starterfeldErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    auto nummern = nummernErsteRunde(t, nurAnwesende);
    if (wdsfMitFreilosen(t, regeln)) {
        const auto gesetzt = wdsfGesetztePaare(t, nurAnwesende);
        std::erase_if(nummern, [&](int nr) { return std::binary_search(gesetzt.begin(), gesetzt.end(), nr); });
    } else if (const auto sterne = sternchenpaare(t, regeln, nurAnwesende, true); !sterne.empty()) {
        // Sternchenpaare (F I 4.2.4, 4.4.4) tanzen erst ab ihrer Zwischenrunde.
        std::erase_if(nummern, [&](int nr) { return std::binary_search(sterne.begin(), sterne.end(), nr); });
    }
    return nummern;
}

std::string rundenfolgeNichtUmgesetzt(const Regelwerk &regeln, const Turnier &t, int paare)
{
    if (regeln.fehlt)
        return satz("Regelwerk „%1“ ist nicht geladen; ohne Regelwerk legt das Programm keine Runden an.", regeln.fassung);
    if (!wdsfRundenfolge(t, paare, 0, regeln).empty())
        return {};
    // Eigener Ablauf mit eigener Kreuzvorgabe (Anteil, feste Zahl): keine Tabelle nötig.
    if (hatEigenenRundenplan(t, regeln))
        return {};
    if (regeln.regeln.runden.tabelle.empty() && paare > regeln.regeln.runden.endrundePaare
        && !ajsVorgesehen(regeln, t, paare, false).vorgesehen)
        return satz(
            "Rundenfolge und Kreuzvorgabe nach %1: für dieses Regelwerk noch nicht umgesetzt (Regeldatei: nichtUmgesetzt).",
            (regeln.anzeigename.empty() ? regeln.fassung : regeln.anzeigename));
    return {};
}

bool brauchtManuelleKreuzvorgabe(const Regelwerk &regeln, const Turnier &t, int paare)
{
    const auto &runden = regeln.regeln.runden;
    return !regeln.fehlt && regeln.verband == "WDSF" && runden.tabelle.empty()
           && paare > runden.endrundePaare && !rundenfolgeNichtUmgesetzt(regeln, t, paare).empty();
}

int mindestpaareAmTurniertag(const Turnier &t, const Regelwerk &regeln)
{
    return regeln.regeln.runden.mindestpaareTurniertag < 2 && t.meldungen.size() >= 2 ? 1 : 2;
}

bool legeErsteRundeAn(Turnier &t, bool nurAnwesende, const Regelwerk &regeln,
                      std::string *fehler, int manuelleKreuzvorgabe, const std::string &option)
{
    // Ablauf nicht startbar oder von der Engine nicht ausführbar: kein Beginn,
    // kein Rückfall auf Einzel (Regel-Engine Schritt 5).
    if (const std::string sperre = ablaufsperre(t, regeln); !sperre.empty()) {
        if (fehler)
            *fehler = sperre;
        return false;
    }
    const auto nummern = starterfeldErsteRunde(t, nurAnwesende, regeln);
    if (static_cast<int>(nummern.size()) < mindestpaareAmTurniertag(t, regeln)) {
        if (fehler)
            *fehler = nurAnwesende ? satz("Es braucht mindestens zwei anwesende Paare.")
                                   : satz("Es braucht mindestens zwei gemeldete oder anwesende Paare.");
        return false;
    }
    // Mit Sternchen zählen für Tabelle 6.5.4.6 alle Paare im Turnier (auch die gesetzten).
    const bool sterne = sternchenWirksam(t, regeln, nurAnwesende, true);
    const int aufDerFlaeche = static_cast<int>(nummern.size());
    // Freilose zählen auch ohne Check-in: Er ist bis zur zweiten Runde Zeit, die Kreuzvorgabe steht vorher fest.
    const int n = sterne                          ? sternchenPaareImTurnier(t, nurAnwesende, true)
                  : wdsfMitFreilosen(t, regeln)   ? aufDerFlaeche + static_cast<int>(wdsfGesetztePaare(t, false).size())
                                                  : static_cast<int>(nummernErsteRunde(t, nurAnwesende).size());
    const bool manuell = manuelleKreuzvorgabe != 0 && brauchtManuelleKreuzvorgabe(regeln, t, n);
    if (manuell && (manuelleKreuzvorgabe < 2 || manuelleKreuzvorgabe >= aufDerFlaeche)) {
        if (fehler)
            *fehler = satz("Die Kreuzvorgabe muss mindestens zwei und weniger als %1 Paare betragen.", aufDerFlaeche);
        return false;
    }
    if (const std::string m = rundenfolgeNichtUmgesetzt(regeln, t, n); !manuell && !m.empty()) {
        if (fehler)
            *fehler = m;
        return false;
    }
    Runde r;
    r.startnummern = nummern;
    // Einstieg aus dem Ablauf (Regel-Engine Schritt 5): Planungsbaustein und
    // `start`. Einzel: einzel-tso-runden@1/wdsf-open-runden@1, gekapselt.
    const bool wdsfPlan = !manuell && wdsfMitFreilosen(t, regeln);
    std::vector<GeplanteRunde> plan;
    if (wdsfPlan) {
        plan = wdsfRundenfolge(t, n, n - aufDerFlaeche, regeln);
        if (plan.empty()) {
            if (fehler)
                *fehler = satz("Die Zahl der Freilose passt nicht zum WDSF-Rundenplan. Bitte die bestätigten Freilose prüfen.");
            return false;
        }
    }
    Engineschritt einstieg = ersterSchritt(t, regeln, {n, n - aufDerFlaeche, manuell});
    if (einstieg.art == Schrittart::Entscheidung && !einstieg.optionen.empty())
        einstieg = ersterSchritt(t, regeln, {n, n - aufDerFlaeche, manuell, option.empty() ? einstieg.optionen.front() : option});
    if (einstieg.art != Schrittart::Phase || einstieg.ziele.size() != 1) {
        if (fehler)
            *fehler = einstieg.art == Schrittart::Fehler ? einstieg.fehler
                      : einstieg.art == Schrittart::Entscheidung
                          ? satz("Der Ablauf verlangt vor der ersten Runde eine Entscheidung; das kann der geführte Ablauf noch "
                                 "nicht.")
                          : satz("Der Ablauf beginnt mit mehreren Phasen zugleich; das kann der geführte Ablauf noch nicht.");
        return false;
    }
    Schrittziel erstes = einstieg.ziele.front();
    if (wdsfPlan) {
        r.art = plan.front().art;
        r.zuQualifizieren = plan.front().kreuze;
    } else if (erstes.typ == Phasentyp::Auswahl) {
        r.art = Rundenart::Vorrunde;
        const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
        const Phase *phase = bezug.ablauf && !bezug.implizit ? bezug.ablauf->phase(erstes.phase) : nullptr;
        const int eigene = phase ? kreuzvorgabeDerPhase(*phase, n, t.turnierform) : 0;
        r.zuQualifizieren = manuell ? manuelleKreuzvorgabe : eigene > 0 ? eigene : kreuzvorgabeErsteRunde(n, regeln);
        if (r.zuQualifizieren <= 0)
            r.zuQualifizieren = (n + 1) / 2; // 6.5.4.1: mindestens die Hälfte
        if (sterne && !manuell) {
            if (const std::string sperre = sternchenSperreErsteRunde(t, regeln, nurAnwesende); !sperre.empty()) {
                if (fehler)
                    *fehler = sperre;
                return false;
            }
            // F I 6.5.4.7: minus die für die erste Zwischenrunde gesetzten Paare.
            const int gesetzte = static_cast<int>(sternchenpaareFuerRunde(t, 2, regeln, nurAnwesende, true).size());
            r.zuQualifizieren = kreuzvorgabeOhneGesetzte(r.zuQualifizieren, gesetzte);
            if (r.zuQualifizieren < 2 || r.zuQualifizieren >= aufDerFlaeche) {
                if (fehler)
                    *fehler = satz("Kreuzvorgabe nach Abzug der %1 Sternchenpaare (TSO F I 6.5.4.7) liegt nicht zwischen 2 und "
                                   "%2. Bitte die gesetzten Paare prüfen.",
                                   gesetzte, aufDerFlaeche - 1);
                return false;
            }
        }
    } else {
        // Platzierung, oder Sichtung (General Look: Vorrunde ohne Kreuzvorgabe).
        r.art = rundenartDesTyps(erstes.typ, true);
    }
    // Kreuzvorgabe 0 bei bis zu 6 Paaren (z. B. mit Sternchenpaaren): General
    // Look wie die Ableitung (phaseDerRunde), nicht die Auswahlphase des Einstiegs.
    if (istGeneralLook(r) && erstes.typ != Phasentyp::Sichtung) {
        erstes = Schrittziel{};
        erstes.phase = "sichtung";
        erstes.name = "General Look";
        erstes.typ = Phasentyp::Sichtung;
    }
    setzePhase(r, erstes, -1);
    setzeRundenangaben(r, t, regeln);
    if (const Ablaufbezug b = ablaufDesTurniers(t, regeln, false); b.ablauf && !b.implizit)
        if (const Phase *p = b.ablauf->phase(r.phase))
            setzeZielangaben(r, *p, 0);
    if (auto eigene = taenzeImAblauf(t, 0, erstes.phase, regeln); !eigene.empty())
        r.taenze = std::move(eigene);
    t.runden.clear();
    t.runden.push_back(r);
    normalisiere(t);
    belegeAjsVor(t, 0, regeln);
    halteSchnappschussFest(t, 0, regeln);
    if (folgeStehtFest(t.runden.front())) // steht fest, muss niemand losen (JMC)
        loseStartfolge(t, 0, 0, {});
    return true;
}

Ablaufentscheidung entscheidungErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    Ablaufentscheidung e;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const int n = static_cast<int>(nummernErsteRunde(t, nurAnwesende).size());
    if (!b.ausfuehrbar() || b.implizit || n < 2)
        return e;
    const Engineschritt s = ersterSchritt(t, regeln, {n, 0, false});
    if (s.art != Schrittart::Entscheidung || s.optionen.empty())
        return e;
    e.noetig = true;
    e.durch = s.durch;
    e.begruendungPflicht = s.begruendungPflicht;
    for (const std::string &o : s.optionen) {
        const Phase *p = b.ablauf->phase(o);
        e.optionen.push_back({o, p && !p->name.empty() ? p->name : o});
    }
    return e;
}

Ablaufentscheidung offeneEntscheidung(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    Ablaufentscheidung e;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return e;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar() || b.implizit) // Einzel (Schema 1): nie
        return e;
    Schrittanfrage a;
    a.runde = ri;
    a.paare = anzahl;
    const Engineschritt s = naechsterSchritt(t, regeln, a);
    if (s.art != Schrittart::Entscheidung || s.optionen.empty())
        return e; // ohne Optionen: Schnitt der Turnierleitung wie bisher (Zahl der Paare)
    e.noetig = true;
    e.phase = s.phase;
    if (const Phase *p = b.ablauf->phase(s.phase))
        e.phaseName = p->name;
    e.durch = s.durch;
    e.begruendungPflicht = s.begruendungPflicht;
    for (const std::string &o : s.optionen) {
        const Phase *p = b.ablauf->phase(o);
        e.optionen.push_back({o, p && !p->name.empty() ? p->name : o});
    }
    return e;
}

namespace {

bool legeNaechsteRundeAnMit(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                            std::string *fehler, const std::string &option);

} // namespace

bool legeNaechsteRundeAn(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                         std::string *fehler)
{
    return legeNaechsteRundeAnMit(t, ri, anzahl, art, regeln, fehler, {});
}

bool legeNaechsteRundeNachEntscheidungAn(Turnier &t, int ri, int anzahl, const std::string &option,
                                         const std::string &begruendung, const std::string &jetzt,
                                         const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Ablaufentscheidung e = offeneEntscheidung(t, ri, anzahl, regeln);
    if (!e.noetig)
        return nicht(satz("Nach dieser Runde ist keine Entscheidung der Turnierleitung vorgesehen."));
    std::string name;
    for (const auto &[id, n] : e.optionen)
        if (id == option)
            name = n;
    if (name.empty())
        return nicht(satz("Die gewählte Option steht bei dieser Entscheidung nicht zur Wahl."));
    const bool leer = begruendung.find_first_not_of(" \t\r\n") == std::string::npos;
    if (e.begruendungPflicht && leer)
        return nicht(satz("Diese Entscheidung braucht eine Begründung."));
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const Phase *ziel = b.ablauf ? b.ablauf->phase(option) : nullptr;
    const Rundenart art = rundenartDesTyps(ziel ? ziel->typ : Phasentyp::Auswahl, false);
    const std::string nach = rundenName(t, ri);
    const bool ok = istAjsRunde(t.runden[static_cast<std::size_t>(ri)])
                        ? legeFolgerundeNachAjsAn(t, ri, anzahl, art, regeln, fehler, option)
                        : legeNaechsteRundeAnMit(t, ri, anzahl, art, regeln, fehler, option);
    if (!ok)
        return false;
    std::string text = satz("Nach %1 (%2 weiter): %3 gewählt", nach, anzahl, name);
    if (!e.durch.empty())
        text += satz(" (zuständig: %1)", e.durch);
    if (!leer)
        text += satz(". Begründung: %1", begruendung);
    vermerke(t, jetzt, "Entscheidung", text);
    return true;
}

namespace {

bool legeNaechsteRundeAnMit(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                            std::string *fehler, const std::string &option)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return nicht(satz("Keine Vor- oder Zwischenrunde gewählt."));
    if (folgtHoffnungsrunde(t, ri))
        return nicht(satz("Nach dieser Runde ist eine Hoffnungsrunde angelegt. Erst zurücknehmen, dann ohne sie weiter."));
    if (folgtKleinesFinale(t, ri))
        return nicht(satz("Nach dieser Runde sind Kleines und Großes Finale angelegt. Erst zurücknehmen, dann ohne sie weiter."));
    if (anzahl < mindestschnitt(t, t.runden[static_cast<size_t>(ri)]))
        return nicht(satz("Die nächste Runde braucht mindestens zwei Paare."));
    const bool mehrheit = nachMehrheit(t, ri, regeln);
    const std::vector<int> ms = mehrheit ? schnittanalyse(t, ri, regeln).basis.moeglicheSchnitte
                                         : werteKreuzrunde(t, ri, regeln).ergebnis.moeglicheSchnitte;
    if (std::find(ms.begin(), ms.end(), anzahl) == ms.end())
        return nicht(satz("%1 Paare sind kein möglicher Schnitt (Kreuzgleichheit).", anzahl));
    // Zielphase aus dem Ablauf (Regel-Engine Schritt 5). Die Rundenart des
    // Aufrufers ist die Wahl der Turnierleitung; die Engine bildet sie auf die
    // Phase ab (Einzel: Endrunde → „endrunde“, sonst „zwischenrunde“).
    // Entscheidung der Turnierleitung mit Optionen (Schema 2): nur über
    // legeNaechsteRundeNachEntscheidungAn (Begründung, Vermerk), nie still.
    if (option.empty()) {
        if (const Ablaufentscheidung e = offeneEntscheidung(t, ri, anzahl, regeln); e.noetig)
            return nicht(
                satz("Nach dieser Runde verlangt der Ablauf eine Entscheidung der Turnierleitung%1 zwischen %2 Möglichkeiten.",
                     (e.durch.empty() ? std::string() : " (" + e.durch + ")"), e.optionen.size()));
    }
    Schrittanfrage anfrage;
    anfrage.runde = ri;
    anfrage.paare = anzahl;
    // Mehrheit: die Zahl entscheidet, welche Phasen folgen; ein Wunsch nach der
    // Rundenart würde das Kleine Finale abschneiden.
    const bool mitZielzahl = zielzahlphase(t, ri, regeln) != nullptr;
    if (mitZielzahl) // nach der Vorrunde des Diamond Cups scheidet niemand aus, auch nicht über das Netz
        for (const Schnittoption &o : schnittanalyse(t, ri, regeln).optionen)
            if (o.paare == anzahl && o.zulaessigkeit == Zulaessigkeit::Unzulaessig)
                return nicht(o.begruendung);
    if (!mehrheit && !mitZielzahl)
        anfrage.wunsch = phasentypDerArt(art);
    anfrage.option = option;
    const Engineschritt schritt = naechsterSchritt(t, regeln, anfrage);
    if (schritt.art != Schrittart::Phase)
        return nicht(schritt.fehler.empty() ? satz("Der Ablauf sieht nach dieser Runde keine weitere Runde vor.")
                                            : schritt.fehler);
    const Schrittziel &zielphase = schritt.ziele.front();
    const bool platzierung = zielphase.typ == Phasentyp::Platzierung;
    if (schritt.ziele.size() > 1 && !platzierung)
        return nicht(satz("Der Ablauf sieht parallele Auswahlphasen vor; das kann der geführte Ablauf nicht."));
    if (nachWdsfPlan(t, regeln)) {
        const Schnittanalyse analyse = schnittanalyse(t, ri, regeln);
        const Rundenziel ziel = platzierung ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
        bool nurHinweis = false;
        const auto gruende = pruefeSchnittwahl(analyse, anzahl, ziel, &nurHinweis);
        if (!gruende.empty() && !nurHinweis)
            return nicht(gruende.front());
    }
    if (platzierung) {
        // Sternchenpaare steigen nur in Zwischenrunden ein (F I 4.2.4.1); stehen
        // noch welche aus, fielen sie mit einer Endrunde aus dem Ergebnis.
        if (const auto offen = offeneSternchenpaare(t, regeln, ri); !offen.empty()) {
            std::vector<std::string> nr;
            for (int n : offen)
                nr.push_back(std::to_string(n));
            return nicht(satz("Es stehen noch Sternchenpaare aus (%1); sie sind für eine Zwischenrunde gesetzt. Die nächste "
                              "Runde muss eine Zwischenrunde sein.",
                              verbinde(nr, ", ")));
        }
    }
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
    const Runde &vorher = t.runden[static_cast<size_t>(ri)];
    std::vector<Runde> neueRunden;
    for (const Schrittziel &z : inTanzfolge(schritt.ziele)) {
        Runde neu;
        neu.art = bezug.implizit ? art : rundenartDesTyps(z.typ, false);
        // Feld wie bisher (Freilose, Sternchenpaare, Reihenfolge der Kreuzsummen);
        // gleich dem Feld der Engine für „gewaehlte“ (einzel-tso-schnitt@1).
        neu.startnummern = mehrheit || schritt.ziele.size() > 1 ? z.starter : folgefeld(t, ri, anzahl, regeln);
        // Beide Verlierer des Halbfinales sind ausgefallen: kein Battle um Platz 3, das um Platz 1 folgt trotzdem.
        if (vorher.begegnungen && schritt.ziele.size() > 1 && neu.startnummern.empty())
            continue;
        const Phase *phase = bezug.ablauf && !bezug.implizit ? bezug.ablauf->phase(z.phase) : nullptr;
        if (const int soll = phase ? mindestStarter(*phase) : 1; static_cast<int>(neu.startnummern.size()) < soll)
            return nicht(satz("%1 braucht mindestens %2 Starter.", z.name, soll));
        if (!platzierung) {
            const int eigene = phase ? kreuzvorgabeDerPhase(*phase, static_cast<int>(neu.startnummern.size()), t.turnierform, verlangteStarter(t, ri)) : 0;
            neu.zuQualifizieren = eigene > 0 ? eigene
                                             : zielgroesseFolgerunde(t, ri, static_cast<int>(neu.startnummern.size()), regeln);
        }
        // Eingabeart der Vorrunde übernehmen. Gewertet wird vom Wertungsgericht des Turniers
        // (leere Liste): Ersatz und Ausfall gelten damit auch hier (setzeWertungsrichter).
        neu.eingabeart = platzierung ? Eingabeart::Einzelkreuze : vorher.eingabeart;
        // Wer die Kreuze nach jedem Tanz holt, holt auch die Plätze so.
        neu.maske = platzierung && vorher.maske != Eingabemaske::Tanz ? Eingabemaske::Zettel : vorher.maske;
        setzePhase(neu, z, ri);
        setzeRundenangaben(neu, t, regeln);
        if (phase)
            setzeZielangaben(neu, *phase, ri + 1);
        // Dieselbe Phase noch einmal (weitere Zwischenrunde nach Entscheidung der Turnierleitung): eigener Name.
        if ((mehrheit || mitZielzahl) && !platzierung && phase && !phase->wiederholbar && z.phase == vorher.phase)
            neu.bezeichnung = satz("%1. Zwischenrunde", ri + 1);
        if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
            neu.taenze = std::move(eigene);
        // WDSF HB 1.22: Wer sich trotz Rückzug qualifiziert, steht mit Rückzug vor der Runde im neuen Feld (wie bei AJS).
        if (verbandDesTurniers(t) == Verband::WDSF)
            for (const Rundenausfall &x : vorher.ausfaelle)
                if (x.art != Ausfallart::Disqualifikation
                    && std::find(neu.startnummern.begin(), neu.startnummern.end(), x.startnummer) != neu.startnummern.end())
                    neu.ausfaelle.push_back({x.startnummer, 0, x.art, x.entschuldigt, x.begruendung, {}});
        neueRunden.push_back(std::move(neu));
    }
    if (neueRunden.empty())
        return nicht(satz("Für die nächste Runde ist kein Starter übrig."));
    t.runden[static_cast<size_t>(ri)].schnitt = anzahl;
    // Spätere Runden fallen weg: Runde `ri` ist wieder offen (Rücknahme, Schritt 6).
    // Schema 2: eine vom Ablauf gesetzte Phase bleibt (Schritt 8, Kleinfund 5c).
    if (ri + 1 < static_cast<int>(t.runden.size()) && !phaseVomAblaufGesetzt(t, ri, regeln))
        gibPhaseFrei(t.runden[static_cast<size_t>(ri)]);
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.insert(t.runden.end(), neueRunden.begin(), neueRunden.end());
    normalisiere(t);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        belegeAjsVor(t, i, regeln);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        halteSchnappschussFest(t, i, regeln);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        if (folgeStehtFest(t.runden[static_cast<std::size_t>(i)]))
            loseStartfolge(t, i, 0, {});
    return true;
}

} // namespace

// --- Hoffnungsrunde --------------------------------------------------------------

Hoffnungsrundenangebot hoffnungsrundenangebot(const Turnier &t, int ri, const Regelwerk &regeln)
{
    Hoffnungsrundenangebot a;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return a;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar() || b.implizit)
        return a;
    const Phase *p = b.ablauf->phase(phaseImAblauf(t, ri, b));
    const Phase *h = p && !p->hoffnungsrunde.empty() ? b.ablauf->phase(p->hoffnungsrunde) : nullptr;
    if (!h)
        return a;
    a.vorgesehen = true;
    a.phase = h->id;
    a.name = h->name.empty() ? "Hoffnungsrunde" : h->name;
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    a.starter = static_cast<int>(aktiveStarter(t, r).size());
    const int hoechstens = std::min(a.starter - 2, hoechstensMitMajoritaet(t, ri, *p));
    for (int k : kreuzgrenzen(t, r))
        if (k >= 2 && k <= hoechstens)
            a.direkt.push_back(k);
    return a;
}

bool legeHoffnungsrundeAn(Turnier &t, int ri, int direkt, int aufsteiger, const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Hoffnungsrundenangebot a = hoffnungsrundenangebot(t, ri, regeln);
    if (!a.vorgesehen)
        return nicht(satz("Nach dieser Runde sieht das Regelwerk keine Hoffnungsrunde vor."));
    if (direkt < 2)
        return nicht(satz("Mindestens zwei Paare kommen direkt weiter."));
    if (direkt > a.starter - 2)
        return nicht(satz("Für die Hoffnungsrunde müssen mindestens zwei Paare übrig bleiben."));
    if (std::find(a.direkt.begin(), a.direkt.end(), direkt) == a.direkt.end())
        return nicht(satz("%1 Paare sind kein möglicher Schnitt (Kreuzgleichheit).", direkt));
    const int uebrige = a.starter - direkt;
    if (aufsteiger < 1 || aufsteiger >= uebrige)
        return nicht(satz("Aus der Hoffnungsrunde mit %1 Paaren können 1 bis %2 aufsteigen.", uebrige, uebrige - 1));
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln);
    const Phase *phase = bezug.ablauf->phase(a.phase);
    Runde neu;
    {
        const Runde &vorher = t.runden[static_cast<size_t>(ri)];
        neu.art = Rundenart::Zwischenrunde;
        neu.direktWeiter = mehrheitsfeld(t, vorher, direkt);
        for (int nr : aktiveStarter(t, vorher))
            if (std::find(neu.direktWeiter.begin(), neu.direktWeiter.end(), nr) == neu.direktWeiter.end())
                neu.startnummern.push_back(nr);
        std::sort(neu.startnummern.begin(), neu.startnummern.end());
        neu.zuQualifizieren = aufsteiger;
        neu.eingabeart = vorher.eingabeart;
        neu.maske = vorher.maske;
    }
    Schrittziel z;
    z.phase = phase->id;
    z.name = phase->name;
    z.typ = Phasentyp::Auswahl;
    z.feld = "uebrige";
    setzePhase(neu, z, ri);
    setzeRundenangaben(neu, t, regeln);
    if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
        neu.taenze = std::move(eigene);
    Runde &davor = t.runden[static_cast<size_t>(ri)];
    davor.schnitt = direkt;
    davor.schnittVorschlag = 0;
    davor.schnittBegruendung.clear();
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.push_back(std::move(neu));
    normalisiere(t);
    halteSchnappschussFest(t, ri + 1, regeln);
    if (folgeStehtFest(t.runden.back()))
        loseStartfolge(t, ri + 1, 0, {});
    return true;
}

// --- Kleines und Großes Finale mit „+1“ (TAF K.8) -----------------------------------

static void loescheRundenAb(Turnier &t, int ab, const std::string &jetzt);

static const Phase *phaseMitFinalaufteilung(const Turnier &t, int ri, const Ablaufbezug &b)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]) || !b.ausfuehrbar() || b.implizit)
        return nullptr;
    const Phase *p = b.ablauf->phase(phaseImAblauf(t, ri, b));
    return p && p->finalaufteilung.vorgesehen() ? p : nullptr;
}

Finalangebot finalangebot(const Turnier &t, int ri, const Regelwerk &regeln)
{
    Finalangebot a;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const Phase *p = phaseMitFinalaufteilung(t, ri, b);
    if (!p)
        return a;
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    a.starter = static_cast<int>(aktiveStarter(t, r).size());
    for (const auto &[starter, grosses] : p->finalaufteilung.grosses)
        if (starter == a.starter)
            a.vorschlag = grosses;
    a.vorgesehen = a.vorschlag > 0;
    if (!a.vorgesehen)
        return a;
    a.kleinesFinale = b.ablauf->phase(p->finalaufteilung.kleinesFinale)->name;
    a.grossesFinale = "Großes Finale";
    for (int k : kreuzgrenzen(t, r))
        if (k >= 2 && k <= a.starter - 2)
            a.grosse.push_back(k);
    return a;
}

bool legeFinaleAn(Turnier &t, int ri, int grosses, const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Finalangebot a = finalangebot(t, ri, regeln);
    if (!a.vorgesehen)
        return nicht(satz("Nach dieser Runde sieht das Regelwerk kein Kleines und Großes Finale vor."));
    if (std::find(a.grosse.begin(), a.grosse.end(), grosses) == a.grosse.end())
        return nicht(satz("%1 Paare im Großen Finale sind nicht möglich (Kreuzgleichheit oder zu wenige im Kleinen Finale).", grosses));
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln);
    const Phase *p = phaseMitFinalaufteilung(t, ri, bezug);
    const Runde vorher = t.runden[static_cast<size_t>(ri)];
    const std::vector<int> gross = mehrheitsfeld(t, vorher, grosses);
    std::vector<int> klein = aktiveStarter(t, vorher);
    std::erase_if(klein, [&](int nr) { return std::find(gross.begin(), gross.end(), nr) != gross.end(); });
    std::sort(klein.begin(), klein.end());
    std::vector<Runde> neu;
    for (const bool kleines : {true, false}) {
        const Phase *phase = bezug.ablauf->phase(kleines ? p->finalaufteilung.kleinesFinale : p->finalaufteilung.grossesFinale);
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = kleines ? klein : gross;
        r.maske = vorher.maske != Eingabemaske::Tanz ? Eingabemaske::Zettel : vorher.maske;
        r.siegerWeiter = kleines;
        Schrittziel z;
        z.phase = phase->id;
        z.name = phase->name;
        z.typ = Phasentyp::Platzierung;
        z.feld = kleines ? "uebrige" : "gewaehlte";
        z.plaetze.ab = phase->plaetzeAb;
        z.plaetze.anschliessendAn = phase->anschliessendAn;
        setzePhase(r, z, ri);
        setzeRundenangaben(r, t, regeln);
        if (!kleines)
            r.bezeichnung = a.grossesFinale;
        if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
            r.taenze = std::move(eigene);
        neu.push_back(std::move(r));
    }
    Runde &davor = t.runden[static_cast<size_t>(ri)];
    davor.schnitt = grosses;
    davor.schnittVorschlag = 0;
    davor.schnittBegruendung.clear();
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.insert(t.runden.end(), neu.begin(), neu.end());
    normalisiere(t);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i) {
        halteSchnappschussFest(t, i, regeln);
        if (folgeStehtFest(t.runden[static_cast<size_t>(i)]))
            loseStartfolge(t, i, 0, {});
    }
    return true;
}

bool nimmFinaleZurueck(Turnier &t, int ri, const std::string &jetzt)
{
    if (!folgtKleinesFinale(t, ri) || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return false;
    loescheRundenAb(t, ri + 1, jetzt);
    return true;
}

bool siegerFehltImGrossenFinale(const Turnier &t, int ri)
{
    std::vector<int> soll = siegerDesKleinenFinales(t, ri);
    if (soll.empty() || !folgtKleinesFinale(t, ri - 1))
        return false;
    const std::vector<int> &klein = t.runden[static_cast<size_t>(ri)].startnummern;
    std::vector<int> ist = t.runden[static_cast<size_t>(ri) + 1].startnummern;
    std::erase_if(ist, [&](int nr) { return std::find(klein.begin(), klein.end(), nr) == klein.end(); });
    std::sort(soll.begin(), soll.end());
    std::sort(ist.begin(), ist.end());
    return ist != soll;
}

void trageSiegerInsGrosseFinale(Turnier &t, int ri, const std::string &jetzt)
{
    if (!siegerFehltImGrossenFinale(t, ri))
        return;
    const std::vector<int> sieger = siegerDesKleinenFinales(t, ri), folge = startfolge(t, t.runden[static_cast<size_t>(ri) + 1]);
    std::vector<int> feld = direktImGrossenFinale(t, ri - 1);
    Runde &g = t.runden[static_cast<size_t>(ri) + 1];
    const bool gewertet = erfassteWertungen(g) > 0;
    feld.insert(feld.end(), sieger.begin(), sieger.end());
    std::sort(feld.begin(), feld.end());
    g.startnummern = feld;
    g.wertungen.clear();
    g.erfassteZettel.clear();
    g.digitalAbgegeben.clear();
    g.erfassteTanzzettel.clear();
    g.beendet.clear();
    const Rundenauslosung alt = g.auslosung;
    g.auslosung = {};
    std::erase_if(t.stichrunden, [ri](const Stichrunde &s) { return s.nachRunde > ri; });
    normalisiere(t);
    if (!folge.empty()) { // schon ausgelost: die Folge bleibt, der Sieger kommt ans Ende
        std::vector<int> neu;
        for (int nr : folge)
            if (std::find(feld.begin(), feld.end(), nr) != feld.end() && std::find(sieger.begin(), sieger.end(), nr) == sieger.end())
                neu.push_back(nr);
        neu.insert(neu.end(), sieger.begin(), sieger.end());
        setzeStartfolge(t, ri + 1, neu, alt.zeitpunkt);
        t.runden[static_cast<size_t>(ri) + 1].auslosung.herkunft = alt.herkunft;
    }
    std::string nummern;
    for (int nr : sieger)
        nummern += (nummern.empty() ? "" : ", ") + std::to_string(nr);
    vermerke(t, jetzt, "Schnitt", satz("Sieger des Kleinen Finales: Nr. %1 tanzt im Großen Finale als Letzter noch einmal mit.", nummern));
    if (gewertet)
        vermerke(t, jetzt, "Korrektur", satz("Die Wertungen des Großen Finales wurden verworfen, weil sich der Sieger des Kleinen Finales geändert hat."));
}

// Wer nach den heutigen Kreuzen und Ausfällen die angelegte Hoffnungsrunde tanzen müsste.
static std::vector<int> uebrigeNachRunde(const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    const std::vector<int> direkt = mehrheitsfeld(t, r, static_cast<int>(direktQualifizierte(t, ri + 1).size()));
    std::vector<int> n = aktiveStarter(t, r);
    std::erase_if(n, [&](int nr) { return std::find(direkt.begin(), direkt.end(), nr) != direkt.end(); });
    std::sort(n.begin(), n.end());
    return n;
}

bool hoffnungsrundeWeichtAb(const Turnier &t, int ri)
{
    if (!folgtHoffnungsrunde(t, ri))
        return false;
    const Runde &r = t.runden[static_cast<size_t>(ri)], &h = t.runden[static_cast<size_t>(ri) + 1];
    // Fällt ein direkt Qualifiziertes nachträglich aus, bleibt die Festlegung für die anderen richtig.
    std::vector<int> ist = direktQualifizierte(t, ri + 1);
    const int direkt = static_cast<int>(ist.size());
    const std::vector<int> soll = mehrheitsfeld(t, r, direkt), uebrige = uebrigeNachRunde(t, ri);
    if (!h.feldBehalten.empty() && h.feldBehalten == uebrige)
        return false; // mit Begründung so gelassen
    const std::vector<int> grenzen = kreuzgrenzen(t, r);
    std::sort(ist.begin(), ist.end());
    return std::find(grenzen.begin(), grenzen.end(), direkt) == grenzen.end() || ist != soll || !feldPasst(h, uebrige);
}

// Hat die Runde das Feld `soll` (aufsteigend)? Wer nachgerückt ist, gehört dazu; ein Feld, trotz dem sie mit
// Begründung behalten wurde, ist entschieden.
bool feldPasst(const Runde &r, std::vector<int> soll)
{
    if (!r.feldBehalten.empty() && r.feldBehalten == soll)
        return true;
    for (const Nachruecker &n : r.nachgerueckt)
        if (std::find(soll.begin(), soll.end(), n.startnummer) == soll.end())
            soll.push_back(n.startnummer);
    std::sort(soll.begin(), soll.end());
    return soll == r.startnummern;
}

bool folgerundeWeichtAb(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    if (folgtHoffnungsrunde(t, ri))
        return hoffnungsrundeWeichtAb(t, ri);
    if (folgtKleinesFinale(t, ri)) {
        const Runde &r = t.runden[static_cast<size_t>(ri)], &klein = t.runden[static_cast<size_t>(ri) + 1];
        const std::vector<int> ist = direktImGrossenFinale(t, ri), soll = mehrheitsfeld(t, r, static_cast<int>(ist.size()));
        std::vector<int> uebrige = aktiveStarter(t, r);
        std::erase_if(uebrige, [&](int nr) { return std::find(soll.begin(), soll.end(), nr) != soll.end(); });
        std::sort(uebrige.begin(), uebrige.end());
        if (!klein.feldBehalten.empty() && klein.feldBehalten == uebrige)
            return false; // mit Begründung so gelassen
        const std::vector<int> grenzen = kreuzgrenzen(t, r);
        return std::find(grenzen.begin(), grenzen.end(), static_cast<int>(ist.size())) == grenzen.end() || ist != soll || !feldPasst(klein, uebrige);
    }
    if (nachMehrheit(t, ri, regeln)) {
        Schrittanfrage a;
        a.runde = ri;
        a.paare = anzahl;
        const Engineschritt s = naechsterSchritt(t, regeln, a);
        if (s.art != Schrittart::Phase)
            return true;
        const auto ziele = inTanzfolge(s.ziele);
        if (t.runden.size() < static_cast<size_t>(ri) + 1 + ziele.size())
            return true;
        for (std::size_t i = 0; i < ziele.size(); ++i) {
            const Runde &r = t.runden[static_cast<size_t>(ri) + 1 + i];
            if (r.phase != ziele[i].phase || !feldPasst(r, ziele[i].starter))
                return true;
        }
        return false;
    }
    // Seit einer Korrektur geht der Schnitt durch einen Gleichstand (F I 6.5.4.3): So darf niemand weiterkommen, auch
    // wenn die ersten `anzahl` nach Startnummer zufällig die angelegte Runde ergeben.
    // Dieselben Grenzen wie beim Anlegen (legeNaechsteRundeAnMit): Wer verletzt ist oder aufgibt, zählt hier mit, anders
    // als in kreuzgrenzen() für Abläufe mit eigener Auswahl (Formation, JMC, TAF).
    const Runde &r = t.runden[static_cast<size_t>(ri)], &folge = t.runden[static_cast<size_t>(ri) + 1];
    const std::vector<int> feld = folgefeld(t, ri, anzahl, regeln);
    if (!r.begegnungen && istKreuzrunde(r) && anzahl > 0 && (folge.feldBehalten.empty() || folge.feldBehalten != feld)) {
        const std::vector<int> grenzen = vorrundenergebnis(t, ri).moeglicheSchnitte;
        if (!grenzen.empty() && anzahl < grenzen.back() && std::find(grenzen.begin(), grenzen.end(), anzahl) == grenzen.end())
            return true;
    }
    return !feldPasst(folge, feld);
}

bool feldNachKorrekturOffen(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.siegerWeiter)
        return !r.beendet.empty() && siegerFehltImGrossenFinale(t, ri);
    if (istAjsRunde(r)) {
        if (!istAuswahlrunde(r) || r.schnitt < 2 || r.beendet.empty())
            return false;
        const AjsAuswertung e = werteAjsRunde(t, r);
        if (!e.auswertbar || r.schnitt > static_cast<int>(e.rangfolge.size()))
            return false;
        const Runde &folge = t.runden[static_cast<std::size_t>(ri) + 1];
        std::vector<int> feld;
        for (std::size_t i = 0; i < static_cast<std::size_t>(r.schnitt); ++i)
            feld.push_back(e.paare[e.rangfolge[i]].startnummer);
        if (ajsMitSkating(r.ajs.regeln)) // Freilose, wie beim Anlegen (legeFolgerundeNachAjsAn)
            for (int nr : wdsfGesetzteInFolgerunde(t, ri, regeln))
                if (std::find(feld.begin(), feld.end(), nr) == feld.end())
                    feld.push_back(nr);
        const AjsAuswahl w = ajsWeiterkommende(e, r.schnitt, istPlatzierungsrunde(folge));
        std::sort(feld.begin(), feld.end());
        // Alle weiter geht nur bei Gleichstand bis zum letzten Paar (legeFolgerundeNachAjsAn). Löst eine Korrektur ihn auf, gibt es
        // hinter dem letzten keine Grenze mehr, an der es sonst auffiele.
        if (r.zuQualifizieren > 0 && r.schnitt > r.zuQualifizieren && r.schnitt == static_cast<int>(r.startnummern.size())
            && !punkteschnittphase(t, ri, regeln) && !ajsAlleGleichstehend(r, e, istPlatzierungsrunde(folge)))
            return folge.feldBehalten != feld;
        return !(w.mitAllen == r.schnitt || (w.wahl && w.ohne == r.schnitt)) ? folge.feldBehalten != feld : !feldPasst(folge, feld);
    }
    if (folgtHoffnungsrunde(t, ri))
        return istKreuzrunde(r) && !r.beendet.empty() && hoffnungsrundeWeichtAb(t, ri);
    // Eine nur aus den Starterfeldern erkannte Hoffnungsrunde (Import) nennt ihre Zahlen nicht.
    const bool erkannt = (istHoffnungsrunde(t, ri) && r.direktWeiter.empty()) || istHoffnungsrunde(t, ri + 1);
    if (!istKreuzrunde(r) || r.schnitt < mindestschnitt(t, r) || r.beendet.empty() || erkannt)
        return false;
    // Ebenso bei Kreuzen: Kamen ohne Begründung alle weiter und bräuchte es dafür jetzt eine, hat eine Korrektur den Gleichstand aufgelöst.
    if (zielDerRunde(r) > 0 && r.schnitt > zielDerRunde(r) && r.schnitt == static_cast<int>(r.startnummern.size()) && r.schnittBegruendung.empty()
        && !r.begegnungen && !nachMehrheit(t, ri, regeln) && schnittBrauchtBegruendung(schnittanalyse(t, ri, regeln), r.schnitt)) {
        const Runde &folge = t.runden[static_cast<std::size_t>(ri) + 1];
        return folge.feldBehalten.empty() || folge.feldBehalten != folgefeld(t, ri, r.schnitt, regeln);
    }
    return folgerundeWeichtAb(t, ri, r.schnitt, regeln);
}

bool feldZurueckgehalten(const Turnier &t, int ri, const Regelwerk &regeln)
{
    return ri > 0 && ri < static_cast<int>(t.runden.size()) && !folgefeldWarnung(t, ri - 1, regeln).empty();
}

std::string folgefeldWarnung(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return {};
    bool offen = feldNachKorrekturOffen(t, ri, regeln);
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!offen && r.beendet.empty() && !r.siegerWeiter) { // nach „Zurück“: dieselbe Prüfung wie beim Weiter; der Sieger des Kleinen Finales kommt erst mit „Weiter“ dazu
        Turnier x = t;
        x.runden[static_cast<std::size_t>(ri)].beendet = "-";
        offen = feldNachKorrekturOffen(x, ri, regeln);
    }
    return offen ? satz("Veraltet: Nach einer Korrektur ergeben die Wertungen von „%1“ ein anderes Starterfeld als das der angelegten nächsten Runde. "
                        "Nicht aushängen oder ansagen. Im Ablauf zu dieser Runde zurückgehen und mit „Weiter“ die nächste Runde neu anlegen oder ihr Feld mit Begründung behalten.",
                        rundenName(t, ri))
                 : std::string();
}

std::vector<Qualifikationszeile> qualifikationszeilen(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    std::vector<Qualifikationszeile> zeilen;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return zeilen;
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    const Vorrundenergebnis e = vorrundenergebnis(t, ri);
    std::vector<double> rang; // weniger ist besser, wie die Endplätze einer Endrunde
    for (int k : e.kreuze)
        rang.push_back(-k);
    for (int i : e.ausgeschlossen)
        rang[static_cast<size_t>(i)] = 1; // hinter allen Kreuzsummen
    const std::vector<Platzbereich> plaetze = plaetzeAusEndrunde(rang);
    const bool nurMehrheit = mehrheitsphase(t, ri, regeln) != nullptr;
    const std::vector<int> da = antretendePaare(r);
    for (int i : e.reihenfolge) {
        const Platzbereich &p = plaetze[static_cast<size_t>(i)];
        Qualifikationszeile z;
        z.startnummer = r.startnummern[static_cast<size_t>(i)];
        z.kreuze = e.kreuze[static_cast<size_t>(i)];
        z.platz = p;
        // Wer nicht angetreten ist, zählt beim Gleichstand nicht mit.
        const auto tanzte = [&](int nr) { return std::find(da.begin(), da.end(), nr) != da.end(); };
        int gleich = 0;
        for (std::size_t k = 0; k < plaetze.size(); ++k)
            gleich += plaetze[k] == p && tanzte(r.startnummern[k]) ? 1 : 0;
        z.gleichstehende = tanzte(z.startnummer) ? gleich : p.bis - p.von + 1;
        z.gleichstandAmSchnitt = !nurMehrheit && tanzte(z.startnummer) && p.von <= zielDerRunde(r) && zielDerRunde(r) < p.von + gleich - 1;
        zeilen.push_back(z);
    }
    auto haengeDisqualifizierteAn = [&] {
        for (int i : e.ausgeschlossen) {
            Qualifikationszeile z;
            z.startnummer = r.startnummern[static_cast<size_t>(i)];
            z.kreuze = e.kreuze[static_cast<size_t>(i)];
            z.lage = Qualifikationszeile::Lage::Disqualifiziert;
            zeilen.push_back(z);
        }
    };
    for (Qualifikationszeile &z : zeilen)
        if (nieGestartet(t, z.startnummer)) { // steht hinter allen, die getanzt haben
            z.lage = Qualifikationszeile::Lage::NichtAngetreten;
            z.platz = {};
        }
    if (anzahl < mindestschnitt(t, r)) {
        haengeDisqualifizierteAn();
        return zeilen;
    }

    // Felder der Folgerunden: eigener Ablauf aus der Engine (parallele Phasen), sonst wie beim Anlegen.
    std::vector<Schrittziel> ziele;
    if (folgtHoffnungsrunde(t, ri)) { // schon festgelegt
        const Runde &h = t.runden[static_cast<size_t>(ri) + 1];
        Schrittziel direkt, uebrige;
        direkt.starter = h.direktWeiter;
        uebrige.starter = h.startnummern;
        uebrige.feld = "uebrige";
        uebrige.name = rundenName(t, ri + 1);
        ziele = {std::move(direkt), std::move(uebrige)};
    } else if (folgtKleinesFinale(t, ri)) {
        Schrittziel gross, klein;
        gross.starter = direktImGrossenFinale(t, ri);
        klein.starter = t.runden[static_cast<size_t>(ri) + 1].startnummern;
        klein.feld = "uebrige";
        klein.name = rundenName(t, ri + 1);
        ziele = {std::move(gross), std::move(klein)};
    } else if (!ablaufDesTurniers(t, regeln, false).implizit) {
        Schrittanfrage a;
        a.runde = ri;
        a.paare = anzahl;
        if (Engineschritt s = naechsterSchritt(t, regeln, a); s.art == Schrittart::Phase)
            ziele = std::move(s.ziele);
    }
    if (ziele.empty()) {
        Schrittziel z;
        z.starter = folgefeld(t, ri, anzahl, regeln);
        ziele.push_back(std::move(z));
    }
    // Plätze der Ausgeschiedenen, als wären diese Runden schon angelegt.
    Turnier danach = t;
    danach.runden.resize(static_cast<size_t>(ri) + 1);
    for (const Schrittziel &z : ziele) {
        Runde neu;
        neu.art = Rundenart::Zwischenrunde;
        neu.startnummern = z.starter;
        danach.runden.push_back(std::move(neu));
    }
    const std::vector<AusgeschiedenesPaar> aus = ausgeschiedenePaare(danach, ri);
    for (Qualifikationszeile &z : zeilen) {
        if (z.lage == Qualifikationszeile::Lage::NichtAngetreten)
            continue;
        const auto p = std::find_if(aus.begin(), aus.end(), [&](const AusgeschiedenesPaar &x) { return x.startnummer == z.startnummer; });
        if (p != aus.end()) {
            z.lage = Qualifikationszeile::Lage::Ausgeschieden;
            z.platz = {p->platzVon, p->platzBis};
            continue;
        }
        z.lage = Qualifikationszeile::Lage::Weiter;
        for (const Schrittziel &x : ziele)
            if (x.feld == "uebrige" && std::find(x.starter.begin(), x.starter.end(), z.startnummer) != x.starter.end()) {
                z.lage = Qualifikationszeile::Lage::AndereRunde;
                z.runde = x.name;
            }
    }
    haengeDisqualifizierteAn();
    return zeilen;
}

int offeneAnwesenheiten(const Turnier &t, const Regelwerk &regeln)
{
    const auto feld = starterfeldErsteRunde(t, false, regeln); // aufsteigend
    return static_cast<int>(std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        return startet(m) && m.anwesenheit == Anwesenheit::Offen && std::binary_search(feld.begin(), feld.end(), m.startnummer);
    }));
}

Rundenart zielFuerSchnitt(const Turnier &t, int ri, int paare, const Regelwerk &regeln)
{
    // Engine (Schritt 5): Auswahlbaustein der Phase (Einzel: einzel-tso-schnitt@1,
    // beste Einstufung der Schnittanalyse, ohne Einstufung Entscheidung)
    // und `weiter`. Ohne Zielphase (Entscheidung, Fehler) wie bisher die Faustregel.
    Schrittanfrage a;
    a.runde = ri;
    a.paare = paare;
    const Engineschritt s = naechsterSchritt(t, regeln, a);
    if (s.art == Schrittart::Phase && !s.ziele.empty())
        return rundenartDesTyps(s.ziele.front().typ, false);
    // Keine feste 6 (Review-Fund 3): Grenze aus der Regeldatei.
    return paare <= regeln.regeln.runden.endrundePaare ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
}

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

static void stelleGestrichenesWiederHer(Turnier &t, const Gerichtswechsel::Gestrichen &g, int id);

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

bool setzeErsatzwertungsrichter(Turnier &t, int altId, int neuId, const std::string &entschiedenVon)
{
    const auto &ids = t.wertungsrichterIds;
    const auto drin = [](const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    const Gerichtswechsel *ausfall = letzterAusfall(t, altId);
    if (neuId <= 0 || neuId == altId || drin(ids, neuId) || (!drin(ids, altId) && !ausfall))
        return false;
    std::vector<int> neu = ids;
    if (const auto alt = std::find(neu.begin(), neu.end(), altId); alt != neu.end()) {
        *alt = neuId;
    } else { // schon aus dem Gericht: an seiner früheren Stelle einrücken
        neu = wiederEingefuegt(neu, ausfall->vorher, altId);
        *std::find(neu.begin(), neu.end(), altId) = neuId;
    }
    const int ab = gerichtswechselAbRunde(t);
    // WR-Gruppen des Ausgefallenen: vor seinem Ausfall gemerkt, sonst aus der letzten Runde mit ihm.
    std::vector<std::vector<int>> gruppen;
    if (ausfall && !drin(ids, altId)) {
        for (const Gerichtswechsel::Gruppen &g : ausfall->gruppen)
            if (!g.wr.empty())
                gruppen = g.wr;
        for (int i = std::min(ab, static_cast<int>(t.runden.size())) - 1; i >= 0 && gruppen.empty(); --i)
            for (const Wrgruppe &g : t.runden[static_cast<std::size_t>(i)].wrGruppen)
                gruppen.push_back(g.wertungsrichterIds);
    }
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

bool nimmGerichtswechselZurueck(const Veranstaltung &v, Turnier &t, const std::string &jetzt, const std::string &begruendung,
                                const std::string &entschiedenVon)
{
    const auto leer = [](const std::string &s) { return s.find_first_not_of(" \t\n") == std::string::npos; };
    if (!gerichtswechselRuecknahmeGesperrt(t).empty() || leer(begruendung)
        || (!t.ablauf.gerichtswechsel.back().entschiedenVon.empty() && leer(entschiedenVon)))
        return false;
    Gerichtswechsel w = t.ablauf.gerichtswechsel.back();
    t.ablauf.gerichtswechsel.pop_back();
    // Für einen Ausgefallenen eingerückt: Er ist wieder ausgefallen, bei absoluter Wertung in seiner Gruppe, sonst nicht im
    // Gericht. Es zählt die jetzige Runde, sie kann nach dem Einrücken umgestellt worden sein.
    const int laufend = std::min(std::max(t.ablauf.runde, w.abRunde), static_cast<int>(t.runden.size()) - 1);
    const bool wiederAusgefallen = w.neuId && letzterAusfall(t, w.altId);
    const bool ajsAusfall = wiederAusgefallen && laufend >= 0 && istAjsRunde(t.runden[static_cast<std::size_t>(laufend)]);
    const bool kette = !t.ablauf.gerichtswechsel.empty() && t.ablauf.gerichtswechsel.back().nachher == w.vorher;
    if (wiederAusgefallen) {
        w.vorher = w.nachher;
        const auto stelle = std::find(w.vorher.begin(), w.vorher.end(), w.neuId);
        if (stelle != w.vorher.end() && ajsAusfall)
            *stelle = w.altId;
        else if (stelle != w.vorher.end())
            w.vorher.erase(stelle);
    }
    setzeWertungsrichter(t, w.vorher);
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
    if (!w.neuId && std::erase(t.ablauf.ajsAusgefallen, w.altId) > 0)
        for (std::size_t i = static_cast<std::size_t>(std::max(0, w.abRunde)); i < t.runden.size(); ++i)
            if (istAjsRunde(t.runden[i]))
                setzeAjsAusgefallen(t.runden[i].ajs, w.altId, false);
    if (ajsAusfall) {
        t.ablauf.ajsAusgefallen.push_back(w.altId);
        for (std::size_t i = static_cast<std::size_t>(std::max(0, w.abRunde)); i < t.runden.size(); ++i)
            if (istAjsRunde(t.runden[i]))
                setzeAjsAusgefallen(t.runden[i].ajs, w.altId, true);
    }
    if (wiederAusgefallen && kette)
        stimmeGerichtswechselAb(t); // sein Ausfall bleibt danach auch zurücknehmbar
    stelleGestrichenesWiederHer(t, w.gestrichen, w.altId);
    auto name = [&v](int id) {
        const Wertungsrichter *x = findeWertungsrichter(v, id);
        return x ? x->kennung + " " + x->name : std::to_string(id);
    };
    std::string text = w.neuId ? satz("Ersatz von Wertungsrichter %1 durch %2 zurückgenommen; das bisherige Wertungsgericht gilt wieder",
                                      name(w.altId), name(w.neuId))
                               : satz("Ausfall von Wertungsrichter %1 zurückgenommen; das bisherige Wertungsgericht gilt wieder", name(w.altId));
    if (!leer(entschiedenVon))
        text += satz(". Entschieden von: %1", entschiedenVon);
    vermerke(t, jetzt, "Wertungsgericht", text + satz(". Begründung: %1", begruendung));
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

std::vector<Starthinweis> starthinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    std::vector<Starthinweis> h;
    using Thema = Startthema;
    const auto dazu = [&h](Thema thema, std::string text, Pruefhinweis::Schwere schwere = Pruefhinweis::Schwere::Warnung) {
        h.push_back({thema, schwere, std::move(text), false});
    };
    if (const std::string m = rundenfolgeNichtUmgesetzt(regelnDesTurniers(v, t), t, static_cast<int>(nummernErsteRunde(t, false).size()));
        !m.empty())
        dazu(Thema::Turnierdaten, m);
    if (const Stichrundenregel *q = qualifikationsregel(t, regelnDesTurniers(v, t));
        q && q->zweck == "qualifikation" && t.meisterschaftsplaetze == 0) // TSO I 21.3
        dazu(Thema::Turnierdaten, satz("Bei den Turnierdaten fehlt, wie viele Plätze zur Deutschen Meisterschaft berechtigen. Ohne diese Zahl "
                                       "erkennt das Programm nicht, ob eine Platzierungsrunde zur Qualifikation nötig ist."));
    if (relegationsregel(t, regelnDesTurniers(v, t)) && t.relegation.empty()) // TSO I 24.5, 25.5
        dazu(Thema::Turnierdaten, satz("Bei dieser Meisterschaft tanzen die Plätze 7 und 8 der 1. Bundesliga und die Plätze 2 und 3 der beiden "
                                       "2. Bundesligen die Relegation. Ihre Startnummern fehlen noch („Sonderfall …“, „Relegation …“)."));
    // Veranstaltung über einen Fassungswechsel (Silvester): Die Fassung gilt je Veranstaltung, bestimmt aus dem ersten Tag.
    if (const Verband verband = verbandDesTurniers(t); t.datum.size() >= 10) {
        const std::string gewaehlt = fassungDerVeranstaltung(v, verband);
        const Fassungswahl tag = waehleFassungFuerDatum(verband, t.datum);
        if (!tag.ersatz && !tag.kennung.empty() && tag.kennung != gewaehlt && tag.kennung != fassungFuerDatum(verband, bezugsdatum(v))
            && mitgelieferteFassung(v, t))
            dazu(Thema::Turnierdaten, satz("Am Turniertag gilt die %1, eingestellt ist die %2. Die Fassung gilt für die ganze Veranstaltung; für eine andere "
                                           "das Turnier in einer eigenen Veranstaltung anlegen.",
                                           fassungsName(verband, tag.kennung), fassungsName(verband, gewaehlt)));
    }
    // Die bestätigte Genehmigung der Wertungsrichterzahl steht im Prüfpunkt der Seite
    // (wer, wann); ein zweiter Hinweis darunter wiederholte sie nur.
    for (const Pruefhinweis &p : gerichtshinweise(v, t, k))
        h.push_back({Thema::Wertungsgericht, p.schwere, gerichtstext(p), p.abweichung});
    if (const std::string w = wrAnwesenheitsHinweis(v, t, t.wertungsrichterIds); !w.empty())
        dazu(Thema::Anwesenheit, w);
    if (const std::string a = ajsWertungsrichterHinweis(regelnDesTurniers(v, t), t); !a.empty())
        dazu(Thema::Wertungsgericht, a);
    if (const Wettbewerbsart *w = k.wettbewerbsart) {
        if (!t.startgruppe.empty() && !t.startklasse.empty() && !w->klasseZulaessig(t.startgruppe, t.startklasse, t.turnierart))
            dazu(Thema::Turnierdaten, satz("Klasse %1 ist in der Startgruppe %2 nach dem Regelwerk nicht vorgesehen.", t.startklasse,
                             t.startgruppe));
        else if (!t.startklasse.empty() && !w->klasseInFormZulaessig(t.turnierform, t.startgruppe, t.startklasse, t.turnierart))
            dazu(Thema::Turnierdaten, w->klasseInFormZulaessig(t.turnierform, t.startgruppe, t.startklasse)
                                            ? satz("Klasse %1 der Startgruppe %2 ist für die Turnierform %3 in der Turnierart %4 nach dem "
                                                   "Regelwerk nicht vorgesehen.",
                                                   t.startklasse, t.startgruppe, t.turnierform, t.turnierart)
                                            : satz("Klasse %1 der Startgruppe %2 ist für die Turnierform %3 nach dem Regelwerk nicht vorgesehen.",
                                                   t.startklasse, t.startgruppe, t.turnierform));
        // Aus dem Import kann eine Form kommen, die das Regelwerk nicht führt: keine Mindestzahl, Rundenfolge und Pausen wie im Regelfall.
        if (const std::string x = turnierformHinweis(regelnDesTurniers(v, t), *w, t.turnierform); verbandDesTurniers(t) == Verband::WDSF && !x.empty()) // nur WDSF
            dazu(Thema::Turnierdaten, x);
        // Andere Form, weil dort eine andere Zahl der Wertungsrichter gilt (Formation, D 8.1.9).
        const std::string praefix = regelnDesTurniers(v, t).regeln.fundstellenPraefix + " ";
        const Turnierform *f = w->turnierform(t.turnierform);
        if (const Turnierform *x = f && std::find(f->andereFormKlassen.begin(), f->andereFormKlassen.end(), t.startklasse) != f->andereFormKlassen.end()
                                       ? w->turnierform(f->andereForm) : nullptr)
            dazu(Thema::Turnierdaten, satz("Startklasse %1: Zu prüfen ist, ob die Turnierform „%2“ gemeint ist. Dort werten %3 statt %4 "
                                           "Wertungsrichter (%5).", t.startklasse, x->name, x->wertungsrichterSoll, f->wertungsrichterSoll,
                                           praefix + f->andereFormFundstelle));
        for (const std::string &x : starterzahlHinweise(v, t, *w, praefix)) // I 5, 54.5.4
            dazu(Thema::Meldungen, x);
        // Zusammen durchzuführende Startgruppen und Startklassen (F III 70.6, 70.7, 71.6, 71.7).
        const auto zusammen = [&](const Zusammenlegung *z, const std::string &was) {
            if (z)
                dazu(Thema::Turnierdaten, satz("%1 wird zusammen durchgeführt als „%2“; getrennt nur mit Genehmigung des LTV auf Antrag (%3).", was,
                                 z->name, regelnDesTurniers(v, t).regeln.fundstellenPraefix + " " + z->fundstelle));
        };
        zusammen(Wettbewerbsart::zusammenMit(w->gruppenZusammen, t.startgruppe, t.turnierform), t.startgruppe);
        if (const Zusammenlegung *z = Wettbewerbsart::zusammenMit(w->klassenZusammen, t.startklasse, t.turnierform, t.startgruppe, w))
            zusammen(z, satz("Klasse %1", t.startklasse));
        const auto soll = w->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
        if (!soll.empty() && !istBreitensportwettbewerb(t) && // dort legt die Ausschreibung die Tänze fest
            !w->taenzeRegelgerecht(t.taenze, t.turnierart, t.startklasse, t.startgruppe)) {
            if (const int n = w->tanzanzahl(t.turnierart, t.startklasse, t.startgruppe))
                dazu(Thema::Taenze, satz("Tänze weichen vom Regelwerk ab (%1 %2: Anzahl %3, wählbar %4).", t.startklasse, t.turnierart, n,
                                 verbinde(soll, ", ")));
            else
                dazu(Thema::Taenze, satz("Tänze weichen vom Regelwerk ab (%1 %2: %3).", t.startklasse, t.turnierart, verbinde(soll, ", ")));
        }
    }
    if (t.rollen.beisitzerIds.empty() && beisitzerVorgesehen(t))
        dazu(Thema::Turnierleitung, satz("Kein Beisitzer benannt."));
    for (const std::string &x : sonderstartDoppelmeldungen(v, t))
        dazu(Thema::Meldungen, x);
    for (const std::string &n : {wdsfNummernHinweis(v, t), nummernkonfliktHinweis(v, t)})
        if (!n.empty())
            dazu(Thema::Startnummern, n);
    // Equality-Paare (TSO 2027 Anhang 8): Zulassung nur als Hinweis.
    for (const std::string &x : zulassungshinweiseImTurnier(v, t))
        dazu(Thema::Meldungen, x);
    // Doppelstart (TSO F I 5.3): nur Auffälliges, als Hinweis.
    for (const std::string &x : doppelstarthinweiseImTurnier(v, t))
        dazu(Thema::Meldungen, x);
    // Kombiniertes Turnier (TSO F I 6.1/6.2): Zulässigkeit, Genehmigung.
    for (const std::string &x : kombinationshinweise(v, t))
        dazu(Thema::Kombination, x);
    // Rundenfolge, zu der die TSO schweigt oder sich widerspricht (F I 6.5.1.2, 6.5.4.6).
    if (verbandDesTurniers(t) == Verband::DTV && !istBreitensportwettbewerb(t))
        for (const std::string &x : rundenfolgeHinweise(t, static_cast<int>(nummernErsteRunde(t, false).size()), regelnDesTurniers(v, t)))
            dazu(Thema::Meldungen, x);
    // Sternchenpaare (F I 4.2.4, 4.4.4, 6.5.4.7): Schwelle, Tabelle 4.2.4.5, Kreuzvorgabe.
    for (const std::string &x : sternchenHinweise(t, regelnDesTurniers(v, t)))
        dazu(Thema::Meldungen, x);
    return h;
}

std::vector<std::string> schrittHinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k,
                                         const std::string &jetzt)
{
    std::vector<std::string> h;
    const int ri = t.ablauf.runde;
    const Runde *r = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<size_t>(ri)] : nullptr;
    for (const Meldung &m : t.meldungen) // in jedem Schritt: Eine vergessene Sperre fehlte sonst im Ergebnis
        if (istGesperrt(v, m.starterId))
            h.push_back(satz("Nr. %1 ist vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter.", m.startnummer));
    if (t.ablauf.schritt != Ablaufschritt::Pruefung) // dort in starthinweise
        if (std::string x = partnermeldungenHinweis(v, t); !x.empty())
            h.push_back(std::move(x));
    // Nach einer Korrektur schon beim Werten und beim Ergebnis sagen, nicht erst am Turnierende (kern/abschluss.cpp).
    if (t.ablauf.schritt == Ablaufschritt::Wertung || t.ablauf.schritt == Ablaufschritt::Endrundenergebnis)
        for (int davor = 0; davor < ri; ++davor)
            if (feldNachKorrekturOffen(t, davor, regelnDesTurniers(v, t)))
                h.push_back(satz("%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden",
                                 rundenName(t, davor + 1), rundenName(t, davor)));
    // WDSF: Kreuz für ein Paar, das nicht getanzt hat. Die Chairperson entscheidet, ob es dabei bleibt (annahmen.h WDSF-K1).
    if ((t.ablauf.schritt == Ablaufschritt::Wertung || t.ablauf.schritt == Ablaufschritt::Qualifikation) && r) {
        const auto &ids = effektiveWertungsrichter(t, *r);
        std::string zettel;
        for (std::size_t j = 0; j < ids.size(); ++j)
            if (!umsetzbareKreuze(t, *r, ids[j]).empty()) {
                const Wertungsrichter *x = findeWertungsrichter(v, ids[j]);
                zettel += (zettel.empty() ? "" : ", ") + (x && !x->kennung.empty() ? x->kennung : wrKennung(static_cast<int>(j)));
            }
        if (!zettel.empty())
            h.push_back(satz("Zettel %1: Kreuz für ein Paar, das nicht getanzt hat. Es zählt nicht. Die Chairperson kann es beim Erfassen der "
                             "Wertungen umsetzen lassen („Sonderfall …“, „Kreuze umsetzen …“).", zettel));
    }
    if ((t.ablauf.schritt == Ablaufschritt::Wertung || t.ablauf.schritt == Ablaufschritt::Qualifikation) && r && ri + 1 == std::ssize(t.runden))
        if (const std::string x = uneingecheckteGesetzte(t, ri, regelnDesTurniers(v, t)); !x.empty())
            h.push_back(x);
    switch (t.ablauf.schritt) {
    case Ablaufschritt::Pruefung: {
        for (Starthinweis &x : starthinweise(v, t, k))
            h.push_back(std::move(x.text));
        break;
    }
    case Ablaufschritt::Checkin: {
        for (const std::string &x : sonderstartDoppelmeldungen(v, t))
            h.push_back(x);
        for (const std::string &n : {wdsfNummernHinweis(v, t), nummernkonfliktHinweis(v, t)})
            if (!n.empty())
                h.push_back(n);
        for (const std::string &x : zulassungshinweiseImTurnier(v, t)) // Equality-Paare (Anhang 8)
            h.push_back(x);
        for (const std::string &x : doppelstarthinweiseImTurnier(v, t)) // Doppelstart (F I 5.3)
            h.push_back(x);
        // Sternchenpaare (DM/RLT, F I 4.2.4, 4.4.4): nicht in der ersten Runde;
        // sie müssen erst vor dem Anlegen ihrer Zwischenrunde eingecheckt sein.
        if (const auto sterne = sternchenpaare(t, regelnDesTurniers(v, t), true, true); t.runden.empty() && !sterne.empty()) {
            std::vector<std::string> nr;
            for (int n : sterne)
                nr.push_back(std::to_string(n));
            h.push_back(satz("%1 %2 nicht in der Vorrunde und %3 erst in der Zwischenrunde ein, für die sie gesetzt sind "
                             "(Startnummern %4; TSO F I 4.2.4/4.4.4).",
                             sterne.size(), (sterne.size() == 1 ? satz("Sternchenpaar tanzt") : satz("Sternchenpaare tanzen")),
                             (sterne.size() == 1 ? "steigt" : "steigen"), verbinde(nr, ", ")));
        }
        // WDSF Open: bestätigte Freilose (Meldung::gesetztFuerRunde, z. B. aus dem Import)
        // sichtbar machen – sie fehlen in der ersten Runde und steigen in der zweiten ein.
        if (const Regelwerk &rw = regelnDesTurniers(v, t);
            t.runden.empty() && wdsfMitFreilosen(t, rw)) {
            const auto frei = wdsfGesetztePaare(t, false);
            std::vector<std::string> nr;
            for (int n : frei)
                nr.push_back(std::to_string(n));
            if (!frei.empty())
                h.push_back(satz(
                    "%1 %2 erst in der zweiten Runde ein (Startnummern %3).", frei.size(),
                    (frei.size() == 1 ? satz("Paar hat ein Freilos und steigt") : satz("Paare haben ein Freilos und steigen")),
                    verbinde(nr, ", ")));
            const int gemeldet = static_cast<int>(nummernErsteRunde(t, false).size());
            if (wdsfPlanIstVorschlag(t, gemeldet, rw))
                h.push_back(satz("Für %1 Paare hat die WDSF keine Rundentabelle: Die Rundenfolge ist ein Vorschlag. Von der Runde mit 96 Paaren an tanzen alle; "
                                 "zusätzliche Freilose bestätigt der Sports Director.", gemeldet));
            if (const int max = wdsfHoechstensGesetzt(t, gemeldet, rw); max >= 0 && static_cast<int>(frei.size()) > max)
                h.push_back(max == 0 ? satz("Das WDSF Competition Management sieht bei %1 Paaren keine Freilose vor.", gemeldet)
                                     : satz("Das WDSF Competition Management sieht bei %1 Paaren höchstens %2 Freilose vor.",
                                            gemeldet, max));
        }
        if (const std::string x = t.runden.empty() ? uneingecheckteGesetzte(t, -1, regelnDesTurniers(v, t)) : std::string(); !x.empty())
            h.push_back(x);
        if (!t.datum.empty() && !t.uhrzeit.empty()) {
            const long long angesetzt = minutenAus(t.datum + "T" + t.uhrzeit);
            const long long nun = minutenAus(jetzt);
            if (angesetzt >= 0 && nun >= 0 && nun < angesetzt)
                h.push_back(verbandDesTurniers(t) == Verband::WDSF
                                ? satz("Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung der Chairperson, bitte vermerken.", t.uhrzeit)
                                : satz("Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung des Turnierleiters, bitte vermerken.", t.uhrzeit));
        }
        // WR-Check-in: nur Hinweis, nur wenn am Tag schon jemand eingecheckt ist.
        if (const std::string w = wrAnwesenheitsHinweis(v, t, t.wertungsrichterIds); !w.empty())
            h.push_back(w);
        break;
    }
    case Ablaufschritt::Rundenermittlung: {
        if (r) // WR-Check-in vor dem Start der Runde (nur Hinweis)
            if (const std::string w = wrAnwesenheitsHinweis(v, t, effektiveWertungsrichter(t, *r)); !w.empty())
                h.push_back(w);
        if (ri > 0) {
            const int m = minutenSeitRundenende(t, ri - 1, jetzt);
            const Pausenvorgabe p = pausenvorgabe(t, ri - 1, regelnDesTurniers(v, t));
            if (m >= 0 && m < p.minuten)
            {
                const std::string uhr = uhrzeitAus(minutenAus(t.runden[static_cast<size_t>(ri) - 1].beendet) + p.minuten);
                const std::string fs = !p.fundstelle.empty() ? p.fundstelle
                                       : tsoFundstelle(regelnDesTurniers(v, t), p.nachGeneralLook ? Fundstelle::GeneralLookPause
                                                                                                : Fundstelle::PauseZwischenRunden);
                h.push_back(p.pflicht ? satz("Frühestens ab %1 Uhr (%2 %3 Minuten, %4).",
                                             uhr, satz("Pause mindestens"), p.minuten, fs)
                                      : satz("Empfohlen ab %1 Uhr (Pause %2 Minuten, %3).",
                                             uhr, p.minuten, fs));
            }
        }
        break;
    }
    case Ablaufschritt::Wertung: {
        if (!r)
            break;
        if (istKreuzrunde(*r)) {
            if (r->eingabeart == Eingabeart::Einzelkreuze) {
                // Eine Zeile mit den betroffenen Zetteln statt einer je Tanz und Wertungsrichter;
                // nur erfasste Zettel, ein noch leerer ist keine Abweichung. Die Zahlen je Tanz
                // zeigt der Zettel selbst.
                const auto &ids = effektiveWertungsrichter(t, *r);
                std::string zettel;
                for (std::size_t j = 0; j < ids.size(); ++j) {
                    if (zettelzustand(t, *r, ids[j]) != Zettelzustand::Abweichend)
                        continue;
                    const Wertungsrichter *x = findeWertungsrichter(v, ids[j]);
                    zettel += (zettel.empty() ? "" : ", ") + (x && !x->kennung.empty() ? x->kennung : std::to_string(j + 1));
                }
                if (!zettel.empty())
                    h.push_back(verbandDesTurniers(t) == Verband::DTV
                                    ? satz("Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet, TSO F I 6.7.3).",
                                           r->zuQualifizieren, zettel)
                                    : satz("Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet).", r->zuQualifizieren, zettel));
            }
        } else {
            const Endrundenauswertung e = werteEndrundeImTurnier(t, *r);
            h.insert(h.end(), e.hinweise.begin(), e.hinweise.end());
        }
        const bool ajs = istAjsRunde(*r); // sonst stehen die Vermerke dieser Runde einzeln unter dem Zettel
        if (ajs && !r->ausfaelle.empty())
            h.push_back(satz("%1 Ausfall/Ausfälle in dieser Runde vermerkt.", r->ausfaelle.size()));
        // Schrittbegrenzung (TSO F I 10): Vermerke dieser Runde und Prüfung aller Vermerke.
        if (ajs && !r->schrittvermerke.empty()) {
            int dq = 0;
            for (const Schrittvermerk &s : r->schrittvermerke)
                dq += s.disqualifikation;
            h.push_back(satz("Schrittbegrenzung: %1 Verwarnung(en), %2 Disqualifikation(en) in dieser Runde vermerkt.",
                             r->schrittvermerke.size() - dq, dq));
        }
        for (const auto &p : pruefeSchrittbegrenzung(t, regelnDesTurniers(v, t)))
            h.push_back(satz("Schrittbegrenzung: %1", p.text));
        for (const auto &p : pruefeTrickbegrenzung(t, regelnDesTurniers(v, t))) // TSO G I 8.3.1
            h.push_back(p.text);
        break;
    }
    case Ablaufschritt::Qualifikation: {
        if (!r || !istKreuzrunde(*r) || folgtHoffnungsrunde(t, ri))
            break;
        const Schnittanalyse a = schnittanalyse(t, ri, regelnDesTurniers(v, t));
        const bool wdsfOpen = nachWdsfPlan(t, regelnDesTurniers(v, t));
        // Schreibt das Regelwerk den gewählten Schnitt vor, gibt es nichts zu entscheiden.
        const int o = schnittoption(a, r->schnitt);
        const bool vorgeschrieben = o >= 0 && a.optionen[static_cast<std::size_t>(o)].zulaessigkeit == Zulaessigkeit::Pflicht;
        if (a.basis.platzgleichheitAmTeiler && !vorgeschrieben)
            h.push_back(
                wdsfOpen ? satz("Platzgleichheit am Schnitt (WDSF E.8.1.2).")
                : !r->direktWeiter.empty()
                    ? satz("Platzgleichheit am Schnitt der Hoffnungsrunde.")
                    : satz("Platzgleichheit am Teiler: mehr Paare als vorgesehen können weiterkommen (TSO F I 6.5.4.3)."));
        if (!stichrundeNachRunde(t, ri, r->schnitt > 0 ? r->schnitt : static_cast<int>(a.basis.starter.size()), regelnDesTurniers(v, t)).empty())
            h.push_back(satz("Stichrunde wegen Gleichstand über einen Meisterschaftsplatz ist Pflicht (%1).",
                             fundstelle(regelnDesTurniers(v, t), Fundstelle::StichrundePflicht)));
        if (a.vorschlag < 0)
            h.push_back(
                wdsfOpen ? satz("Die Chairperson entscheidet über den Finalschnitt und vermerkt ihre Begründung.")
                         : satz("Die TSO regelt diesen Fall nicht ausdrücklich: der Turnierleiter entscheidet mit Begründung."));
        if (ri + 1 < static_cast<int>(t.runden.size()) && r->schnitt >= mindestschnitt(t, *r)
            && folgerundeWeichtAb(t, ri, r->schnitt, regelnDesTurniers(v, t)))
            h.push_back(satz("Die schon angelegte nächste Runde hat ein anderes Starterfeld und wird beim Weiter ersetzt."));
        break;
    }
    case Ablaufschritt::Endrundenergebnis: {
        if (!r || istKreuzrunde(*r))
            break;
        const Endrundenauswertung e = werteEndrundeImTurnier(t, *r);
        if (!e.auswertbar)
            break;
        // Aus dem Gesamtergebnis: Nach einer Disqualifikation können andere auf Platz 1 aufrücken (WDSF).
        const Gesamtergebnis ohneStich = gesamtergebnisOhneStichrunden(t);
        const auto ersten = std::count_if(ohneStich.zeilen.begin(), ohneStich.zeilen.end(), [](const Ergebniszeile &z) {
            return z.status == Ergebnisstatus::Platziert && z.platz.von == 1;
        });
        // Eigener Ablauf: Stichrunde nur um die dort genannten Plätze.
        if (const Regelwerk &rw = regelnDesTurniers(v, t); !r->plaetze.leer() && !stichrundeNachWahl(t, rw)) {
            const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw);
            h.insert(h.end(), e.hinweise.begin(), e.hinweise.end());
            if (a.siegerDisqualifiziert)
                h.push_back(satz("Der Sieger ist disqualifiziert: Das Regelwerk sieht einen Redance der beiden Nächsten um Platz 1 vor."));
            else if (a.moeglich)
                h.push_back(satz("Platz %1 ist geteilt: Das Regelwerk sieht eine Stichrunde vor.", platzText(a.platz)));
            else if (const auto st = stichrundenhinweise(t, rw); !st.empty())
                h.insert(h.end(), st.begin(), st.end());
            else if (stichrundeIndex(t, Stichrundenzweck::PlatzEins) < 0
                     && std::any_of(e.ergebnis.plaetze.begin(), e.ergebnis.plaetze.end(), [](const Endplatz &p) { return p.geteilt; }))
                h.push_back(satz("Mindestens ein Platz bleibt geteilt; eine Stichrunde sieht das Regelwerk dafür nicht vor."));
            break;
        }
        if (ersten > 1) {
            const Regelwerk &rw = regelnDesTurniers(v, t);
            if (const auto st = stichrundenhinweise(t, rw); !st.empty())
                h.insert(h.end(), st.begin(), st.end());
            else if (const Stichrundenanlass a = stichrundeUmPlatzEins(t, rw); a.moeglich) {
                if (bleibtGeteilt(t, a)) // sonst sagt es das Hindernis vor „Weiter“
                    h.push_back(satz("Platz 1 bleibt geteilt."));
            } else if (stichrundeIndex(t, Stichrundenzweck::PlatzEins) < 0 && !ajsEinstufung(r->ajs.regeln)) // sonst steht der Stand vor „Weiter“
                h.push_back(satz("Platz 1 ist geteilt. %1", gleichstandPlatzEinsHinweis(rw)));
        }
        for (const Ergebniszeile &z : ohneStich.zeilen)
            if (z.status == Ergebnisstatus::Platziert && z.letzteRunde == static_cast<int>(r - t.runden.data()) && z.platz.geteilt() && z.platz.von >= 2) {
                h.push_back(satz("Mindestens ein Platz ist nach allen Skating-Regeln geteilt."));
                break;
            }
        break;
    }
    case Ablaufschritt::Turnierende:
        for (std::string &x : abschlusslageImTurnier(v, t, k.abschluss).wertungsgerichtHinweise)
            h.push_back(std::move(x));
        break; // die offenen Punkte stehen in der Liste der Seite, nicht noch einmal als Hinweis
    }
    return h;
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
static void loescheRundenAb(Turnier &t, int ab, const std::string &jetzt)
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

std::string lasseTanzWeg(Turnier &t, int ri, const std::string &tanz, const std::string &entschiedenVon)
{
    if (!tanzWeglassenMoeglich(t, ri))
        return satz("Einen Tanz weglassen geht nur bei WDSF-Turnieren mit fünf Tänzen, in einer Vor- oder Zwischenrunde.");
    if (!tanz.empty() && std::find(t.taenze.begin(), t.taenze.end(), tanz) == t.taenze.end())
        return satz("%1 gehört nicht zu den Tänzen des Turniers.", tanz);
    if (!tanz.empty() && entschiedenVon.empty())
        return satz("Es fehlt, wer entschieden hat, dass der Tanz wegfällt.");
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    // Wer vor der Runde ausfällt (abTanz 0), stört nicht: Bei ihm zählt keine Stelle eines Tanzes.
    if (!r.beendet.empty() || erfassteWertungen(r) > 0 || !r.ajs.abzuege.empty() || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty()
        || !r.lifts.empty() || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [](const Rundenausfall &a) { return a.abTanz > 0; }))
        return satz("Ein Tanz lässt sich nur weglassen, bevor in der Runde etwas erfasst ist.");
    const std::vector<std::string> alt = effektiveTaenze(t, r);
    // Eine geänderte Reihenfolge bleibt: Was wieder dazukommt, steht vor dem Tanz, der im Turnier darauf folgt.
    std::vector<std::string> neu = alt;
    for (std::size_t i = t.taenze.size(); i-- > 0;)
        if (std::find(neu.begin(), neu.end(), t.taenze[i]) == neu.end())
            neu.insert(i + 1 < t.taenze.size() ? std::find(neu.begin(), neu.end(), t.taenze[i + 1]) : neu.end(), t.taenze[i]);
    std::erase(neu, tanz);
    if (neu != alt) {
        std::vector<int> stelle; // je neuem Tanz seine bisherige Stelle, -1 = kommt dazu
        for (const std::string &x : neu) {
            const auto it = std::find(alt.begin(), alt.end(), x);
            stelle.push_back(it == alt.end() ? -1 : static_cast<int>(it - alt.begin()));
        }
        if (hatAuslosung(r) && r.auslosung.gruppen.size() == alt.size()) {
            Auslosung gruppen;
            for (std::size_t i = 0; i < stelle.size(); ++i) {
                const int s = stelle[i];
                gruppen.push_back(r.auslosung.gruppen[static_cast<std::size_t>(std::max(s, 0))]); // nicht je Tanz gelost: alle gleich
                if (s >= 0 || !r.auslosung.jeTanz)
                    continue;
                // Je Tanz gelost: nur der zurückkehrende Tanz bekommt neue Gruppen, die übrigen bleiben (und ihre Ausdrucke).
                std::vector<int> nummern;
                for (const auto &g : gruppen.back())
                    nummern.insert(nummern.end(), g.begin(), g.end());
                std::sort(nummern.begin(), nummern.end());
                const auto saat = static_cast<std::uint64_t>(r.auslosung.startwert) * 31 + i + 1;
                gruppen.back() = loseGruppen(nummern, 1, static_cast<int>(gruppen.back().size()), saat, true).front();
            }
            r.auslosung.gruppen = std::move(gruppen);
            for (Rundenausfall &a : r.ausfaelle)
                if (a.gruppen.size() == alt.size()) {
                    std::vector<int> g;
                    for (int s : stelle)
                        g.push_back(a.gruppen[static_cast<std::size_t>(std::max(s, 0))]);
                    a.gruppen = std::move(g);
                }
        } else {
            r.auslosung = {};
            for (Rundenausfall &a : r.ausfaelle)
                a.gruppen.clear();
        }
        if (r.ajs.tanzarten.size() == alt.size()) {
            std::vector<AjsTanzart> arten;
            for (int s : stelle)
                arten.push_back(s < 0 ? AjsTanzart::Gruppe : r.ajs.tanzarten[static_cast<std::size_t>(s)]);
            r.ajs.tanzarten = std::move(arten);
        }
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
    if (ersatz > 0 && i < r.startnummern.size()) {
        if (etwasErfasst(r, i) || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &x) { return x.startnummer == ersatz; }))
            return nachrueckerHindernis(r, i);
    }
    if (nurPruefen)
        return {};
    const std::vector<int> gruppen = a->gruppen;
    const bool vorRunde = a->abTanz <= 0;
    r.ausfaelle.erase(a);
    if (ersatz > 0 && i < r.startnummern.size()) {
        r.nachgerueckt.erase(n);
        for (auto &tanz : r.auslosung.gruppen)
            for (auto &g : tanz)
                std::replace(g.begin(), g.end(), ersatz, startnummer);
        entferneAusRunde(r, i);
    }
    if (vorRunde && hatAuslosung(r)) {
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
    normalisiere(t);
    return {};
}

bool streicheAusLaufenderRunde(Turnier &t, int ri, int id)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    Runde &r = t.runden[static_cast<size_t>(ri)];
    std::vector<int> ids = effektiveWertungsrichter(t, r);
    const auto it = std::find(ids.begin(), ids.end(), id);
    if (it == ids.end())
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
    auto &l = t.ablauf.gerichtswechsel;
    if (const auto x = std::find_if(l.rbegin(), l.rend(), [id](const Gerichtswechsel &e) { return e.altId == id; }); x != l.rend())
        x->gestrichen = std::move(g);
    normalisiere(t);
    return true;
}

// Gegenstück zu streicheAusLaufenderRunde: Was die übrigen inzwischen abgegeben haben, bleibt.
static void stelleGestrichenesWiederHer(Turnier &t, const Gerichtswechsel::Gestrichen &g, int id)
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
    // Nach Kennung, nicht nach Stelle: Jeder behält seine eigenen Wertungen, gleich wie viele inzwischen wechselten.
    const std::vector<int> jetzige = effektiveWertungsrichter(t, r);
    // Nur er kommt dazu. Wer vor oder nach ihm gestrichen wurde, folgt seiner eigenen Rücknahme.
    const auto stelle = [](const std::vector<int> &l, int wr) { return std::find(l.begin(), l.end(), wr) - l.begin(); };
    const std::vector<int> &folge = std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), id) != t.wertungsrichterIds.end()
                                        ? t.wertungsrichterIds : g.wertungsrichterIds;
    std::vector<int> gericht = jetzige;
    if (std::find(gericht.begin(), gericht.end(), id) == gericht.end())
        gericht.insert(std::find_if(gericht.begin(), gericht.end(), [&](int wr) {
            const auto p = stelle(folge, wr);
            return p < static_cast<std::ptrdiff_t>(folge.size()) && p > stelle(folge, id);
        }), id);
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
    normalisiere(t);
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

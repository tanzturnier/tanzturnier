#include "kern/verfahren.h"
#include "kern/paarsperre.h"
#include "kern/satz.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"

#include <algorithm>

namespace tz {

namespace {

// --- Hüllen über den vorhandenen Funktionen (keine eigene Rechnung) ----------

std::string kreuzsummeUnvollstaendig(const Turnier &t, const Runde &r) { return kreuzrundeUnvollstaendig(t, r); }

Rundenergebnis werteKreuzsumme(const Turnier &t, const Runde &r)
{
    Rundenergebnis e;
    e.kennung = kKreuzsumme;
    e.art = Ergebnisart::Rangschluessel;
    e.vollstaendig = kreuzrundeUnvollstaendig(t, r).empty();
    // Kreuzsummen sind jederzeit verwendbar (nicht erfasste Kreuze zählen nicht),
    // wie bisher im Gesamtergebnis und bei den Ausgeschiedenen.
    e.auswertbar = true;
    e.liegtVor = kreuzeLiegenVor(r);
    const std::vector<int> summen = kreuzsummenDerRunde(r); // je Starter wie r.startnummern
    // WDSF HB 1.22: Wer sich vor der Runde zurückzieht, ist Letzter, auch hinter Paaren mit 0 Kreuzen.
    const std::vector<int> da = verbandDesTurniers(t) == Verband::WDSF ? antretendePaare(r) : r.startnummern;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        // Im K.-o. zählen die Stimmen nur für die eigene Begegnung; die Verlierer reiht die Setzliste (kern/stichrunde.h).
        e.starter.push_back({r.startnummern[i], i < summen.size() && !r.begegnungen ? summen[i] : 0, 0,
                             std::find(da.begin(), da.end(), r.startnummern[i]) == da.end()});
    return e;
}

std::string endrundeUnvollstaendig(const Turnier &t, const Runde &r)
{
    const Endrundenauswertung a = werteEndrundeImTurnier(t, r);
    if (!a.vollstaendig)
        return satz("Noch nicht alle Plätze eingegeben.");
    return a.fehler.empty() ? std::string() : a.fehler.front();
}

Rundenergebnis werteSkating(const Turnier &t, const Runde &r)
{
    const Endrundenauswertung a = werteEndrundeImTurnier(t, r); // Lifts, Ausfälle, Regeln 1–11
    Rundenergebnis e;
    e.kennung = kSkating;
    e.art = Ergebnisart::Platz;
    e.vollstaendig = a.vollstaendig;
    e.auswertbar = a.auswertbar;
    e.liegtVor = a.auswertbar;
    e.fehler = a.fehler;
    e.hinweise = a.hinweise;
    if (a.auswertbar)
        for (std::size_t i = 0; i < a.ergebnis.plaetze.size(); ++i)
            e.starter.push_back({i < r.startnummern.size() ? r.startnummern[i] : 0, 0, a.ergebnis.plaetze[i].platz, false});
    return e;
}

Rundenergebnis werteMajoritaetDerRunde(const Turnier &t, const Runde &r)
{
    // Eingaben wie in der Endrunde (Lifts, Ausfälle, Prüfung je Tanz); gerechnet
    // wird nur der eine Tanz bzw. Vortrag nach Regeln 5–8.
    const Endrundenauswertung a = werteEndrundeImTurnier(t, r);
    Rundenergebnis e;
    e.kennung = kMajoritaet;
    e.art = Ergebnisart::Platz;
    e.vollstaendig = a.vollstaendig;
    e.fehler = a.fehler;
    e.hinweise = a.hinweise;
    if (a.wertungen.size() != 1) {
        e.fehler.push_back(satz("%1 wertet genau einen Tanz bzw. Vortrag (Anhang 2 Regeln 5–8); die Runde hat %2.",
                                std::string(kMajoritaet), a.wertungen.size()));
        return e;
    }
    e.auswertbar = a.auswertbar;
    e.liegtVor = a.auswertbar;
    if (a.auswertbar) {
        // Regeln 5–8, danach ggf. die Gleichstandsregel der WR-Gruppe (kern/formation.h).
        const std::vector<double> &plaetze = a.ergebnis.tanzplaetze.front();
        for (std::size_t i = 0; i < plaetze.size(); ++i)
            e.starter.push_back({i < r.startnummern.size() ? r.startnummern[i] : 0, 0, plaetze[i], false});
    }
    return e;
}

Endergebnis werteMajoritaetTabelle(const std::vector<TanzWertungen> &wertungen)
{
    Endergebnis e;
    if (wertungen.size() != 1)
        return e; // nur ein Tanz bzw. Vortrag
    e.tanzplaetze.push_back(werteTanz(wertungen.front()));
    const std::vector<double> &plaetze = e.tanzplaetze.front();
    for (double p : plaetze) {
        Endplatz x;
        x.summe = p;
        x.platz = p;
        x.regel = 9; // ein Tanz: Platz = Tanzplatz, Regeln 10/11 entfallen
        x.geteilt = std::count(plaetze.begin(), plaetze.end(), p) > 1;
        e.plaetze.push_back(x);
    }
    return e;
}

std::string ajsUnvollstaendig(const Turnier &t, const Runde &r)
{
    const AjsAuswertung a = werteAjsRunde(t, r);
    if (!a.fehler.empty())
        return a.fehler.front();
    return a.vollstaendig ? std::string() : satz("Noch nicht alle AJS-Wertungen eingegeben.");
}

Rundenergebnis werteAjsDerRunde(const Turnier &t, const Runde &r)
{
    const AjsAuswertung a = werteAjsRunde(t, r);
    Rundenergebnis e;
    e.kennung = auswertungskennung(r);
    e.art = istPlatzierungsrunde(r) ? Ergebnisart::Platz : Ergebnisart::Rangschluessel;
    e.vollstaendig = a.vollstaendig;
    e.auswertbar = a.auswertbar;
    e.liegtVor = a.auswertbar;
    e.fehler = a.fehler;
    e.hinweise = a.hinweise;
    for (const AjsPaarergebnis &p : a.paare)
        e.starter.push_back({p.startnummer, p.gesamt, static_cast<double>(p.platz.von), p.letzter});
    return e;
}

std::vector<Auswertungsbaustein> baueKatalog()
{
    std::vector<Auswertungsbaustein> k;
    {
        Auswertungsbaustein b;
        b.kennung = kKreuzsumme;
        b.familie = "kreuzsumme";
        b.version = 1;
        b.bezeichnung = "Kreuzsumme";
        b.grundlage = SATZTEXT("Summe der Kreuze aller Tänze und Wertungsrichter je Paar");
        b.erfassung = {Erfassungsart::Kreuze, 1};
        b.unvollstaendig = kreuzsummeUnvollstaendig;
        b.werte = werteKreuzsumme;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kSkating;
        b.familie = "skating";
        b.version = 1;
        b.bezeichnung = "Skating";
        b.grundlage = SATZTEXT("Majoritätssystem mit Skating, Anhang 2 Regeln 1–11");
        b.erfassung = {Erfassungsart::Plaetze, 1};
        b.unvollstaendig = endrundeUnvollstaendig;
        b.werte = werteSkating;
        b.werteTabelle = werteEndrunde;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kMajoritaet;
        b.familie = "majoritaet";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Majorität (ein Tanz)");
        b.grundlage = SATZTEXT("Majoritätssystem, Anhang 2 Regeln 5–8, ein Durchgang");
        b.erfassung = {Erfassungsart::Plaetze, 1};
        b.unvollstaendig = endrundeUnvollstaendig;
        b.werte = werteMajoritaetDerRunde;
        b.werteTabelle = werteMajoritaetTabelle;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kAjs3;
        b.familie = "ajs";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Absolute Wertung (AJS 3)");
        b.grundlage = SATZTEXT("WDSF Absolute Judging System, Rechenregel docs/wdsf-ajs-berechnung.md");
        b.erfassung = {Erfassungsart::AjsWerte, 2};
        b.unvollstaendig = ajsUnvollstaendig;
        b.werte = werteAjsDerRunde;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kAjs24;
        b.familie = "ajs-skating";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Absolute Wertung mit Skating (AJS 24)");
        b.grundlage = SATZTEXT("Punkte werden zu Kreuzen, im Finale zu Plätzen nach Skating, Rechenregel docs/wdsf-ajs24.md");
        b.erfassung = {Erfassungsart::AjsWerte, 4};
        b.unvollstaendig = ajsUnvollstaendig;
        b.werte = werteAjsDerRunde;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kNotensumme;
        b.familie = "notensumme";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Notensumme (WDSF Team Match)");
        b.grundlage = SATZTEXT("Offene Noten 1 bis 3 in halben Schritten, alle addiert, die kleinste Summe gewinnt (WDSF Rules G.2)");
        b.erfassung = {Erfassungsart::AjsWerte, 1};
        b.unvollstaendig = ajsUnvollstaendig;
        b.werte = werteAjsDerRunde;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kBuchstaben;
        b.familie = "buchstaben";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Punkte und Buchstaben (Battle-Vorrunde)");
        b.grundlage = SATZTEXT("A = 4, B = 3, C = 2, D = 1, X = 0,5; bei Gleichstand die Zahl der Buchstaben A bis D, dann die Summe der Punkte (TAF E.1.6)");
        b.erfassung = {Erfassungsart::AjsWerte, 1};
        b.unvollstaendig = ajsUnvollstaendig;
        b.werte = werteAjsDerRunde;
        k.push_back(b);
    }
    {
        Auswertungsbaustein b;
        b.kennung = kEinstufung;
        b.familie = "einstufung";
        b.version = 1;
        b.bezeichnung = SATZTEXT("Einstufung in Startklassen (Sichtung)");
        b.grundlage = SATZTEXT("Jeder Wertungsrichter nennt eine Klasse; es gilt die höchste, für die mehr als die Hälfte ist");
        b.erfassung = {Erfassungsart::AjsWerte, 1};
        b.unvollstaendig = ajsUnvollstaendig;
        b.werte = werteAjsDerRunde;
        k.push_back(b);
    }
    return k;
}

} // namespace

// --- Katalog -------------------------------------------------------------------

const std::vector<Auswertungsbaustein> &auswertungsbausteine()
{
    static const std::vector<Auswertungsbaustein> katalog = baueKatalog();
    return katalog;
}

const Auswertungsbaustein *findeAuswertung(const std::string &kennung)
{
    for (const Auswertungsbaustein &b : auswertungsbausteine())
        if (kennung == b.kennung)
            return &b;
    return nullptr;
}

std::string bausteinFehlt(const std::string &kennung)
{
    if (kennung.empty())
        return satz("Die Runde nennt keinen Rechenbaustein; sie wird nicht gerechnet.");
    return satz("Rechenbaustein „%1“ ist in diesem Programmstand nicht umgesetzt; die Runde wird nicht gerechnet.", kennung);
}

const Auswertungsbaustein *auswertungAusRegeldatei(const std::string &verfahren)
{
    if (verfahren == "kreuze")
        return findeAuswertung(kKreuzsumme);
    if (verfahren == "skating")
        return findeAuswertung(kSkating);
    return nullptr; // "keine" oder unbekannt
}

// --- Facetten einer Runde --------------------------------------------------------

Erfassungsart erfassungsart(const Runde &r)
{
    if (r.verfahren == Wertungsverfahren::Ajs)
        return Erfassungsart::AjsWerte;
    return istPlatzierungsrunde(r) ? Erfassungsart::Plaetze : Erfassungsart::Kreuze;
}

std::string auswertungskennung(const Runde &r)
{
    switch (erfassungsart(r)) {
    case Erfassungsart::Kreuze: return kKreuzsumme;
    case Erfassungsart::Plaetze: return r.auswertung.empty() ? std::string(kSkating) : r.auswertung;
    case Erfassungsart::AjsWerte: break;
    }
    return r.ajs.regeln.verfahren.empty() ? std::string(kAjs3) : r.ajs.regeln.verfahren;
}

const Auswertungsbaustein *auswertungDerRunde(const Runde &r)
{
    // Der Baustein muss zur Erfassung der Runde passen: eine AJS-Runde mit
    // „kreuzsumme@1“ im AJS-Block wird nicht als Kreuzrunde gerechnet.
    const Auswertungsbaustein *b = findeAuswertung(auswertungskennung(r));
    return b && b->erfassung.art == erfassungsart(r) ? b : nullptr;
}

Rundenergebnis werteRunde(const Turnier &t, const Runde &r)
{
    if (r.voll) {
        Rundenergebnis e = werteRunde(t.voll ? *t.voll : t, *r.voll);
        nurImFeld(e.starter, r);
        e.fehler.clear();
        e.hinweise.clear();
        return e;
    }
    const std::string kennung = auswertungskennung(r);
    if (const Auswertungsbaustein *b = auswertungDerRunde(r))
        return b->werte(t, r);
    Rundenergebnis e;
    e.kennung = kennung;
    e.art = istPlatzierungsrunde(r) ? Ergebnisart::Platz : Ergebnisart::Rangschluessel;
    e.fehler.push_back(bausteinFehlt(kennung));
    return e;
}

const char *erfassungsartKennung(Erfassungsart a)
{
    switch (a) {
    case Erfassungsart::Kreuze: return "kreuze";
    case Erfassungsart::Plaetze: return "plaetze";
    case Erfassungsart::AjsWerte: return "ajs";
    }
    return "kreuze";
}

// --- Phase -------------------------------------------------------------------------

Phasentyp phasentypDerRunde(const Runde &r)
{
    if (r.phasentyp)
        return *r.phasentyp;
    if (r.art == Rundenart::Endrunde)
        return Phasentyp::Platzierung;
    return istGeneralLook(r) ? Phasentyp::Sichtung : Phasentyp::Auswahl;
}

Phasentyp phasentypDerArt(Rundenart a)
{
    return a == Rundenart::Endrunde ? Phasentyp::Platzierung : Phasentyp::Auswahl;
}

Rundenart rundenartDesTyps(Phasentyp typ, bool ersteRunde)
{
    switch (typ) {
    case Phasentyp::Platzierung: return Rundenart::Endrunde;
    case Phasentyp::Sichtung: return Rundenart::Vorrunde;
    case Phasentyp::Auswahl: break;
    }
    return ersteRunde ? Rundenart::Vorrunde : Rundenart::Zwischenrunde;
}

std::string phaseDerRunde(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!r.phase.empty())
        return r.phase;
    if (istPlatzierungsrunde(r))
        return "endrunde";
    if (phasentypDerRunde(r) == Phasentyp::Sichtung)
        return "sichtung";
    // Wie rundenName: erste Runde Vorrunde, Hoffnungsrunde aus dem Starterfeld,
    // sonst Zwischenrunde.
    if (ri == 0)
        return "vorrunde";
    if (istHoffnungsrunde(t, ri))
        return "hoffnungsrunde";
    return "zwischenrunde";
}

int rundeDerPhase(const Turnier &t, const std::string &kennung)
{
    if (kennung.empty())
        return -1;
    for (int i = static_cast<int>(t.runden.size()) - 1; i >= 0; --i)
        if (phaseDerRunde(t, i) == kennung)
            return i;
    return -1;
}

int feldquelle(const Turnier &t, int ri)
{
    if (ri <= 0 || ri >= static_cast<int>(t.runden.size()))
        return -1;
    const int f = t.runden[static_cast<std::size_t>(ri)].feldAus.runde;
    return f >= 0 && f < ri ? f : ri - 1;
}

void uebernehmePhase(Rundenteilnahme &x, const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    x.feldAus = r.feldAus.runde >= 0 ? feldquelle(t, ri) : -1;
    x.direktWeiter = r.direktWeiter;
    if (!istPlatzierungsrunde(r) || r.plaetze.leer())
        return;
    if (r.plaetze.ab > 0) {
        x.plaetzeAb = r.plaetze.ab;
        return;
    }
    const int k = rundeDerPhase(t, r.plaetze.anschliessendAn);
    // Unbekannte Phase: auf eine Stelle hinter allen Runden zeigen; setzeGesamtergebnis
    // lässt die Paare dann ohne Platz (mit Hinweis), statt ihnen Platz 1 zu geben.
    x.anschliessendAn = k >= 0 ? k : static_cast<int>(t.runden.size());
}

// --- Platzierung -------------------------------------------------------------------

bool istPlatzierungsrunde(const Runde &r) { return phasentypDerRunde(r) == Phasentyp::Platzierung; }

int indexDerPlatzierungsrunde(const Turnier &t)
{
    int ohneVorgabe = -1, irgendeine = -1;
    for (int i = static_cast<int>(t.runden.size()) - 1; i >= 0; --i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (!istPlatzierungsrunde(r))
            continue;
        if (r.plaetze.ab == 1)
            return i;
        if (ohneVorgabe < 0 && r.plaetze.leer())
            ohneVorgabe = i;
        if (irgendeine < 0)
            irgendeine = i;
    }
    return ohneVorgabe >= 0 ? ohneVorgabe : irgendeine;
}

bool gehoertZurEndrunde(const Turnier &t, int ri)
{
    return ri >= 0 && ri < static_cast<int>(t.runden.size())
           && (ri == indexDerPlatzierungsrunde(t) || t.runden[static_cast<std::size_t>(ri)].phase == "platz-drei");
}

const Runde *platzierungsrunde(const Turnier &t)
{
    const int i = indexDerPlatzierungsrunde(t);
    return i < 0 ? nullptr : &t.runden[static_cast<std::size_t>(i)];
}

bool platzierungErreicht(const Turnier &t) { return !t.runden.empty() && istPlatzierungsrunde(t.runden.back()); }

bool platzierungAusgewertet(const Turnier &t)
{
    if (t.voll)
        return platzierungAusgewertet(*t.voll);
    if (!platzierungErreicht(t))
        return false;
    if (!werteRunde(t, t.runden.back()).auswertbar)
        return false;
    // Parallele Platzierungsphasen davor (mit Platzvorgabe, z. B. Kleines Finale
    // vor dem Großen getanzt) müssen ebenfalls stehen. Ohne Vorgabe zählt wie
    // bisher nur die letzte Runde (Altdatei mit zwei Endrunden).
    for (int i = static_cast<int>(t.runden.size()) - 2; i >= 0; --i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (!istPlatzierungsrunde(r))
            break;
        if (!r.plaetze.leer() && !werteRunde(t, r).auswertbar)
            return false;
    }
    return true;
}

std::vector<double> werteMajoritaet(const TanzWertungen &wertungen) { return werteTanz(wertungen); }

} // namespace tz

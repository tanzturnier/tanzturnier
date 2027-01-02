#include "digiregeln.h"
#include "digibogen.h"
#include "digihilfen.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/engine.h"
#include "kern/phasenstand.h"
#include "kern/punktzettel.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz::digi {

// Starterbezeichnung der Wettbewerbsart (Regel-Engine Schritt 8, kern/engine.h)
// in festen Texten eines Turniers; „Paar/Paare“ (Einzel) und ohne Turnier
// unverändert. Nur auf feste Texte vor .arg() anwenden.
QString starterSatz(const Veranstaltung &v, const Turnier *t, const QString &text)
{
    if (!t)
        return text;
    const Starterbezeichnung b = starterbezeichnung(*t, regelnDesTurniers(v, *t));
    if (b.standard())
        return text;
    return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, false));
}

// Ausgefallene Paare eines Tanzes (Runde::ausfaelle, ab diesem Tanz): für sie
// wird kein Wert verlangt (AJS: werteAjs zählt sie ab abTanz nicht).
std::set<int> ausgefalleneImTanz(const Runde &r, int tanz)
{
    std::set<int> s;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= tanz)
            s.insert(a.startnummer);
    return s;
}

std::vector<int> liftsImTanz(const std::vector<std::vector<int>> &lifts, std::size_t tanz)
{
    return tanz < lifts.size() ? lifts[tanz] : std::vector<int>{};
}

// Letzter Platz eines Tanzes: Neben einem „L“, der schlechtesten Wertung (TSO F I 6.7.2), ist es der letzte der
// Runde, sonst die Zahl der Paare, die Plätze bekommen.
int letzterPlatz(int n, int lifts, int starter)
{
    return lifts > 0 ? starter : n;
}

// Wie viele Paare teilen sich den Platz `letzter`, ein „L“ mitgezählt, wenn die übrigen der `n` Paare mit Platz
// genau 1 bis zur Zahl der übrigen haben? 0 = das Muster passt nicht.
int mehrereLetzte(const std::vector<int> &plaetze, int n, int lifts, int letzter)
{
    const int k = static_cast<int>(std::count(plaetze.begin(), plaetze.end(), letzter));
    if (k < (lifts > 0 ? 1 : 2) || k >= n)
        return 0;
    for (int platz = 1; platz <= n - k; ++platz)
        if (std::count(plaetze.begin(), plaetze.end(), platz) != 1)
            return 0;
    return std::any_of(plaetze.begin(), plaetze.end(), [&](int x) { return x > n - k && x != letzter; }) ? 0 : k + lifts;
}

bool wertetNicht(const Runde *r, int wertungsrichterId)
{
    return r && istAjsRunde(*r) && ajsAusgefallen(r->ajs, wertungsrichterId);
}

bool istEndrunde(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Runde *r = findeRunde(v, f);
    return r && istPlatzierungsrunde(*r);
}

int kreuzvorgabe(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Runde *r = findeRunde(v, f);
    return r && istAuswahlrunde(*r) ? r->zuQualifizieren : 0;
}

bool meldetPaare(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Turnier *t = findeTurnier(v, f.turnierId);
    return t && f.tanz < 0 && verbandDesTurniers(*t) == Verband::WDSF;
}

bool kreuzzahlFest(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Turnier *t = findeTurnier(v, f.turnierId);
    const Runde *r = findeRunde(v, f);
    const int vorgabe = kreuzvorgabe(v, f);
    if (!t || !r || vorgabe <= 0 || verbandDesTurniers(*t) != Verband::WDSF) // nur WDSF
        return false;
    for (std::size_t i = 0; i < f.taenze.size(); ++i) {
        const std::set<int> aus = ausgefalleneImTanz(*r, static_cast<int>(i));
        if (std::count_if(f.startnummern.begin(), f.startnummern.end(), [&](int nr) { return !aus.count(nr); }) < vorgabe)
            return false;
    }
    return true;
}

// Der Wertungsrichter erkennt einen Lift und wertet „L“ (TSO F I 6.7.2), in jeder Runde. WDSF und absolute
// Wertung kennen das nicht, bei Formationen sind es 0 Punkte in TQ (G I 17.6).
bool liftErlaubt(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Runde *r = findeRunde(v, f);
    const Turnier *t = findeTurnier(v, f.turnierId);
    return r && t && f.tanz < 0 && !r->einzelvortrag && regelnDesTurniers(v, *t).regeln.schalter.liftVermerkDurchWr;
}

int festStand(const Veranstaltung &v, const DigiFreigabe &f, int tanz)
{
    const Runde *r = findeRunde(v, f);
    return 1 + kreuzvorgabe(v, f) + 1000 * (r ? static_cast<int>(ausgefalleneImTanz(*r, tanz).size()) : 0);
}

std::vector<std::string> gebieteVon(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId)
{
    const Runde *r = findeRunde(v, f);
    return r && f.taenze.size() == 1 ? wertungsgebiete(*r, wertungsrichterId) : std::vector<std::string>{};
}

QStringList punktBefunde(const Veranstaltung &v, const DigiFreigabe &f, const std::vector<std::string> &gebiete,
                                     const std::vector<std::vector<int>> &punkte, const std::vector<int> &werte)
{
    QStringList l;
    if (gebiete.empty())
        return l;
    const Runde *r = findeRunde(v, f);
    for (const std::string &s : pruefePunktzettel(f.startnummern, r ? ausgefalleneImTanz(*r, 0) : std::set<int>{}, punkte, werte, istEndrunde(v, f)))
        l << q(s);
    return l;
}

// Plätze nur für die Paare, die diesen Tanz noch tanzen.
static bool endrundentanzFertig(const Runde *r, const DigiFreigabe &f, int tanz, const std::vector<int> &werte, const std::vector<int> &lifts)
{
    const int n = static_cast<int>(f.startnummern.size());
    if (static_cast<int>(werte.size()) != n)
        return false;
    std::set<int> aus = r ? ausgefalleneImTanz(*r, tanz) : std::set<int>{};
    int mitL = 0;
    for (int nr : lifts)
        mitL += aus.insert(nr).second ? 1 : 0;
    std::vector<int> plaetze;
    for (std::size_t s = 0; s < werte.size(); ++s)
        if (!aus.count(f.startnummern[s]))
            plaetze.push_back(werte[s]);
    const int paare = static_cast<int>(plaetze.size());
    const std::set<int> verschieden(plaetze.begin(), plaetze.end());
    const bool jeEinmal = static_cast<int>(verschieden.size()) == paare && (paare == 0 || (*verschieden.begin() == 1 && *verschieden.rbegin() == paare));
    return jeEinmal || mehrereLetzte(plaetze, paare, mitL, letzterPlatz(paare, mitL, n)) > 0;
}

int fertigeTaenze(const Veranstaltung &v, const DigiFreigabe &f, const std::vector<std::vector<int>> &werte, const std::vector<std::vector<int>> &lifts)
{
    const Runde *r = findeRunde(v, f);
    const bool endrunde = istEndrunde(v, f);
    const int vorgabe = kreuzvorgabe(v, f);
    int fertig = 0;
    for (std::size_t d = 0; d < werte.size(); ++d) {
        if (endrunde) {
            fertig += endrundentanzFertig(r, f, static_cast<int>(d), werte[d], liftsImTanz(lifts, d)) ? 1 : 0;
            continue;
        }
        const int kreuze = static_cast<int>(std::count(werte[d].begin(), werte[d].end(), 1));
        fertig += (vorgabe > 0 ? kreuze == vorgabe : kreuze > 0) ? 1 : 0;
    }
    return fertig;
}

AjsAufgabe ajsVorgabe(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId)
{
    AjsAufgabe vorgabe;
    const Runde *r = findeRunde(v, f);
    if (!r || f.tanz < 0 || f.tanz >= static_cast<int>(r->ajs.tanzarten.size()))
        return vorgabe;
    vorgabe.gruppe = ajsGruppeVon(r->ajs, wertungsrichterId);
    vorgabe.solo = ajsTanzart(*r, f.tanz) == AjsTanzart::Solo;
    vorgabe.skating = ajsMitSkating(r->ajs.regeln);
    if (vorgabe.skating) {
        for (const AjsSpalte &s : ajsSpalten(r->ajs, f.tanz, vorgabe.gruppe))
            vorgabe.komponenten << q(s.kuerzel).replace(QLatin1Char('+'), QStringLiteral(" + "));
        vorgabe.werte = static_cast<int>(vorgabe.komponenten.size());
        return vorgabe;
    }
    if (r->ajs.regeln.immerZweiWerte && r->ajs.regeln.werteJeWrSolo != 2) { // Vorträge mit einem, drei, vier oder fünf Werten
        for (const AjsSpalte &s : ajsSpalten(r->ajs, f.tanz, vorgabe.gruppe))
            vorgabe.komponenten << q(s.kuerzel);
        vorgabe.werte = static_cast<int>(vorgabe.komponenten.size());
        return vorgabe;
    }
    vorgabe.werte = vorgabe.solo ? 2 : 1;
    QString komponenten = q(ajsKomponentenDerGruppe(r->ajs.regeln, vorgabe.gruppe, ajsTanzart(*r, f.tanz)));
    komponenten.remove(QStringLiteral(" (ein Wert)"));
    if (vorgabe.solo && komponenten.contains(QStringLiteral(" + ")))
        vorgabe.komponenten = komponenten.split(QStringLiteral(" + "), Qt::SkipEmptyParts);
    else if (!komponenten.isEmpty())
        vorgabe.komponenten = {komponenten};
    return vorgabe;
}

int fehlendeAjsWerte(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen &b)
{
    const Runde *r = findeRunde(v, f);
    if (!r || b.werte.size() != 1 || b.werte[0].size() != f.startnummern.size())
        return static_cast<int>(f.startnummern.size());
    const std::size_t spalten = static_cast<std::size_t>(ajsVorgabe(v, f, b.wertungsrichterId).werte);
    const std::set<int> aus = ausgefalleneImTanz(*r, f.tanz);
    int fehlend = 0;
    for (std::size_t i = 0; i < f.startnummern.size(); ++i) {
        if (aus.count(f.startnummern[i]))
            continue;
        const std::vector<int> w = ajsBogenwerte(b, i, spalten);
        fehlend += std::any_of(w.begin(), w.end(), [](int x) { return x < 0; });
    }
    return fehlend;
}

QStringList unklareAjsWerte(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId, const std::vector<int> &w1,
                                        const std::vector<std::vector<int>> &weitere)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, f, &t);
    if (!r || !ajsMitSkating(r->ajs.regeln))
        return {};
    DigiBogen b;
    b.werte = {w1};
    b.werte2 = weitere;
    Runde probe = *r;
    const std::size_t spalten = static_cast<std::size_t>(ajsVorgabe(v, f, wertungsrichterId).werte);
    for (std::size_t s = 0; s < f.startnummern.size(); ++s)
        setzeAjsWerte(probe.ajs, f.tanz, f.startnummern[s], wertungsrichterId, ajsBogenwerte(b, s, spalten));
    QStringList l;
    for (const AjsUnklar &u : ajsUnklareWerte(*t, probe, wertungsrichterId, f.tanz))
        l << q(ajsUnklarText(probe.ajs, u)) + QLatin1Char('.');
    return l;
}

bool passtNoch(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, f, &t);
    return r && r->startnummern == f.startnummern && effektiveTaenze(*t, *r) == f.taenze
           && effektiveWertungsrichter(*t, *r) == f.wertungsrichterIds && digiAjsAbdruck(*r) == f.ajsAbdruck
           && f.tanz < static_cast<int>(f.taenze.size()) && (f.tanz < 0) == f.ajsAbdruck.empty()
           && (f.bausteinAbdruck.empty() || schnappschussText(r->schnappschuss) == f.bausteinAbdruck);
}

QString freigabeHindernis(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, turnierId, rundenIndex, &t);
    if (!r)
        return QSATZ("Turnier oder Runde nicht gefunden.");
    if (r->startnummern.empty())
        return starterSatz(v, t, QSATZ("Die Runde hat noch keine Paare."));
    if (effektiveWertungsrichter(*t, *r).empty())
        return QSATZ("Der Runde sind keine Wertungsrichter zugeteilt.");
    if (effektiveTaenze(*t, *r).empty())
        return QSATZ("Die Runde hat keine Tänze.");
    if (istAjsRunde(*r)) {
        if (!r->ajs.regelnUnlesbar.empty() || !ajsVerfahrenUmgesetzt(r->ajs.regeln.verfahren))
            return QSATZ("Das AJS-Verfahren „%1“ der Runde ist in diesem Programm nicht umgesetzt.").arg(q(r->ajs.regeln.verfahren));
        if (const std::vector<std::string> maengel = pruefeAjsFestlegung(*t, *r); !maengel.empty())
            return QSATZ("AJS-Festlegung unvollständig: %1").arg(q(maengel.front()));
        if (tanz < 0 || tanz >= static_cast<int>(effektiveTaenze(*t, *r).size()))
            return QSATZ("Diesen Tanz gibt es in der Runde nicht.");
        return {};
    }
    if (tanz >= 0)
        return QSATZ("Nur absolut gewertete Runden (AJS) werden je Tanz freigegeben.");
    if (erfassungsart(*r) == Erfassungsart::Kreuze && r->eingabeart == Eingabeart::Kreuzsumme)
        return QSATZ("Digitale Wertung braucht Einzelkreuze, die Runde ist auf Kreuzsummen gestellt.");
    // Die Gruppe bestimmt, welche Gebiete ein Wertungsrichter am Gerät bepunktet.
    return q(wrGruppenHindernis(*t, *r));
}

bool rundeFertig(const DigiStand &s, int turnierId, int rundenIndex, int wertungsrichterId)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(s.veranstaltung, turnierId, rundenIndex, &t);
    if (!r)
        return false;
    const auto da = [&](int tanz) {
        const DigiBogen *b = s.bogen(turnierId, rundenIndex, wertungsrichterId, tanz);
        return b && b->abgesendet;
    };
    if (!istAjsRunde(*r))
        return da(-1);
    const int n = static_cast<int>(effektiveTaenze(*t, *r).size());
    for (int i = 0; i < n; ++i)
        if (!da(i))
            return false;
    return n > 0;
}

// Der Teil des Abdrucks mit den Gruppen des Wertungsgerichts und der Rest; ohne Gruppen bleibt beides leer.
struct Abdruckteile {
    std::string rest;
    std::vector<std::set<std::string>> gruppen;
};

static Abdruckteile teileAbdruck(const std::string &s)
{
    Abdruckteile t;
    const std::size_t von = s.find("|G"), bis = s.find("|T", von == std::string::npos ? 0 : von);
    if (von == std::string::npos || bis == std::string::npos)
        return t;
    t.rest = s.substr(0, von) + s.substr(bis);
    std::string id;
    for (std::size_t i = von + 2; i < bis; ++i) {
        if (s[i] == '[')
            t.gruppen.emplace_back();
        else if (s[i] == ',' && !t.gruppen.empty())
            t.gruppen.back().insert(std::exchange(id, {}));
        else if (s[i] != ']')
            id += s[i];
    }
    return t;
}

static bool inAndererGruppe(const Abdruckteile &t, std::size_t gruppe, const std::string &id)
{
    for (std::size_t h = 0; h < t.gruppen.size(); ++h)
        if (h != gruppe && t.gruppen[h].count(id))
            return true;
    return false;
}

bool nurGerichtGewechselt(const std::string &alt, const std::string &neu)
{
    const Abdruckteile a = teileAbdruck(alt), b = teileAbdruck(neu);
    if (a.rest.empty() || a.rest != b.rest || a.gruppen.size() != b.gruppen.size())
        return false;
    for (std::size_t g = 0; g < a.gruppen.size(); ++g)
        if (a.gruppen[g].size() != b.gruppen[g].size()
            || std::any_of(a.gruppen[g].begin(), a.gruppen[g].end(), [&](const std::string &id) { return inAndererGruppe(b, g, id); })) // wertet jetzt andere Komponenten
            return false;
    return true;
}

} // namespace tz::digi

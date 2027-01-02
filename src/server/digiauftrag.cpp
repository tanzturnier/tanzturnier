#include "digiauftrag.h"
#include "digibogen.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/punktzettel.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>
#include <set>

namespace tz::digi {

static QJsonArray ausgefalleneJson(const Runde &r, int tanz)
{
    QJsonArray ausgefallen;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz <= tanz)
            ausgefallen.append(a.startnummer);
    return ausgefallen;
}

// Startfolge der Einzelvorträge, sonst leer.
static std::vector<int> vortragsfolge(const Turnier &t, const Runde &r)
{
    return r.einzelvortrag ? startfolge(t, r) : std::vector<int>{};
}

// --- Absolute Wertung ------------------------------------------------------------------------------------------

static std::vector<std::vector<int>> ajsHeats(const Runde &r, int tanz)
{
    const auto &g = r.auslosung.gruppen[std::min(static_cast<std::size_t>(tanz), r.auslosung.gruppen.size() - 1)];
    std::set<int> da;
    std::vector<std::vector<int>> heats;
    for (const auto &heat : g) {
        heats.emplace_back();
        for (int nr : heat)
            if (spalte(r.startnummern, nr) >= 0 && da.insert(nr).second)
                heats.back().push_back(nr);
        if (heats.back().empty())
            heats.pop_back();
    }
    if (heats.empty())
        heats.emplace_back();
    for (int nr : r.startnummern) // nie ein Paar verschweigen
        if (!da.count(nr))
            heats.back().push_back(nr);
    return heats;
}

// Heats der Auslosung: das Gerät zeigt nur den laufenden (Handbook 4.1).
// Einzelvorträge (Formation) in Auftrittsfolge (WDSF CR F.7.6), eine Liste.
static QJsonArray ajsGruppen(const Turnier &t, const Runde &r, int tanz)
{
    const std::vector<int> folge = vortragsfolge(t, r);
    if (folge.empty() && !r.auslosung.gruppen.empty() && auslosungPasst(t, r))
        return alsJson(ajsHeats(r, tanz));
    return QJsonArray{QJsonValue(alsJson(folge.empty() ? r.startnummern : folge))};
}

// Volle Namen der Komponenten eines Werts: [{kuerzel, name}, …].
static QJsonArray komponentenNamen(const AjsRegeln &regeln, const QStringList &kuerzel)
{
    QJsonArray eintrag;
    for (const QString &k : kuerzel)
        for (const AjsKomponentenregel &regel : regeln.komponenten)
            if (q(regel.kuerzel) == k)
                eintrag.append(QJsonObject{{"kuerzel", k}, {"name", q(regel.name)}});
    return eintrag;
}

static QJsonObject ajsFestlegung(const Runde &r, const AjsAufgabe &v)
{
    const AjsRegeln &regeln = r.ajs.regeln;
    const bool finale = istPlatzierungsrunde(r);
    QJsonObject aj{{"fassung", q(regeln.fassung)}, {"verfahren", q(regeln.verfahren)},
                   {"gruppe", v.gruppe}, {"komponenten", QJsonArray::fromStringList(v.komponenten)}, {"solo", v.solo}, {"werte", v.werte},
                   {"min", regeln.wertMin}, {"max", regeln.wertMax}, {"schritt", regeln.schritt}};
    if (v.skating) { // AJS 24: im Finale jeder Wert nur einmal, sonst so viele Kreuze je Wert
        aj["skating"] = true;
        aj["finale"] = finale;
        aj["verlangt"] = finale ? 0 : r.zuQualifizieren;
    }
    // „nur Presentation“ gilt für CP in den Gruppentänzen vor dem Finale (Handbook 4.1).
    QJsonArray namen;
    bool cp = false;
    for (const QString &x : v.komponenten) {
        const QStringList kuerzel = x.split(QStringLiteral(" + "), Qt::SkipEmptyParts);
        cp = cp || kuerzel.contains(QStringLiteral("CP"));
        namen.append(komponentenNamen(regeln, kuerzel));
    }
    aj["komponentenNamen"] = namen;
    aj["nurPraesentation"] = cp && !v.solo && !finale;
    return aj;
}

static QJsonObject ajsBogenstand(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen *b, int werteJePaar)
{
    const QJsonArray leer{QJsonValue(QJsonArray())};
    const int fehlend = b ? fehlendeAjsWerte(v, f, *b) : static_cast<int>(f.startnummern.size()) * werteJePaar;
    QJsonObject bj{{"fest", b ? alsJson(b->fest) : QJsonArray()},
                   {"wdsf", b ? b->wdsfPruefsumme : -1},
                   {"revision", b ? b->revision : 0},
                   {"werte", b ? alsJson(b->werte) : leer},
                   {"abgesendet", b && b->abgesendet},
                   {"korrektur", b && b->korrektur},
                   {"fertig", b && fehlend == 0},
                   {"fehlend", fehlend},
                   {"pruefsumme", b ? b->pruefsumme : QString()},
                   {"kurz", b ? kurzePruefsumme(b->pruefsumme) : QString()},
                   {"verworfen", b ? b->verworfen : 0}};
    if (werteJePaar > 1) // bei einem Wert je Paar nähme die Prüfung eine zweite Zeile nicht an
        bj["werte2"] = b ? alsJson(b->werte2) : leer;
    return bj;
}

static void ergaenzeAjs(QJsonObject &o, const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const Turnier &t, const Runde &r,
                        const Uhrabfrage &uhr)
{
    const AjsAufgabe aufgabe = ajsVorgabe(s.veranstaltung, f, wertungsrichterId);
    const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz);
    const std::string &tanz = f.taenze[static_cast<std::size_t>(f.tanz)];
    const int anzahl = static_cast<int>(f.taenze.size());
    o["art"] = "ajs";
    o["tanz"] = f.tanz;
    o["tanzName"] = q(tanz);
    o["taenze"] = QJsonArray{QJsonObject{{"name", q(tanz)}, {"nameEn", tanzEnglisch(tanz)}, {"gruppen", ajsGruppen(t, r, f.tanz)},
                                         {"ausgefallen", ausgefalleneJson(r, f.tanz)}}};
    o["ajs"] = ajsFestlegung(r, aufgabe);
    o["bogen"] = ajsBogenstand(s.veranstaltung, f, b, aufgabe.werte);
    o["taenzeGesamt"] = anzahl;
    // Unterschrift einmal je Runde: beim letzten Tanz und nach jeder Korrektur.
    o["unterschrift"] = f.tanz == anzahl - 1 || (b && b->korrektur);
    if (const auto stand = uhr ? uhr(f) : std::nullopt)
        o["uhr"] = QJsonObject{{"restMs", double(stand->restMs)}, {"dauerMs", double(stand->dauerMs)}};
}

// --- Kreuze und Plätze -----------------------------------------------------------------------------------------

static QJsonArray tanzGruppen(const Turnier &t, const Runde &r, std::size_t tanz, const std::vector<int> &sortiert)
{
    if (r.einzelvortrag) { // jeder tanzt allein: eine Liste in Startfolge statt Gruppen zu je einem Starter
        const std::vector<int> folge = startfolge(t, r);
        return {QJsonValue(alsJson(folge.size() == sortiert.size() ? folge : sortiert))};
    }
    if (!istPlatzierungsrunde(r) && auslosungPasst(t, r) && !r.auslosung.gruppen.empty())
        return alsJson(r.auslosung.gruppen[std::min(tanz, r.auslosung.gruppen.size() - 1)]);
    return {QJsonValue(alsJson(sortiert))};
}

static QJsonArray tanzliste(const Veranstaltung &v, const DigiFreigabe &f, const Turnier &t, const Runde &r, const std::vector<int> &sortiert)
{
    QJsonArray taenze;
    for (std::size_t i = 0; i < f.taenze.size(); ++i) {
        const int tanz = static_cast<int>(i);
        QJsonObject tz{{"name", q(f.taenze[i])}, {"nameEn", tanzEnglisch(f.taenze[i])}, {"gruppen", tanzGruppen(t, r, i, sortiert)},
                       {"ausgefallen", ausgefalleneJson(r, tanz)}, {"stand", festStand(v, f, tanz)}};
        if (istSolotanz(t, r, tanz)) { // „Revised Format“ der WDSF: erst solo, dann in der Gruppe, eine Wertung
            tz["solo"] = true;
            if (const std::vector<int> folge = solofolge(t, r, tanz); !folge.empty())
                tz["solofolge"] = alsJson(folge);
        }
        taenze.append(tz);
    }
    return taenze;
}

// Was das Gerät bei dieser Runde zulässt; nur gesetzt, was gilt.
static void ergaenzeRegeln(QJsonObject &o, const Veranstaltung &v, const DigiFreigabe &f, const Runde &r)
{
    const bool plaetze = istPlatzierungsrunde(r);
    o["art"] = plaetze ? "plaetze" : "kreuze";
    o["kreuzvorgabe"] = plaetze ? 0 : r.zuQualifizieren;
    if (kreuzzahlFest(v, f))
        o["kreuzzahlFest"] = true;
    if (!plaetze && r.begegnungen)
        o["begegnungen"] = true; // die Gruppen sind Paarungen: Ein Kreuz löst das des Gegners ab
    if (plaetze)
        o["mehrereLetzte"] = true; // Paare, die aufgehört haben zu tanzen, teilen sich den letzten Platz (WDSF 7.20, TSO F I 6.7.5)
    if (liftErlaubt(v, f))
        o["lift"] = true;
    if (meldetPaare(v, f) && !plaetze && !r.einzelvortrag)
        o["paarMelden"] = true;
}

static void ergaenzeGebiete(QJsonObject &o, const Veranstaltung &v, const Turnier &t, const Runde &r, const std::vector<std::string> &gebiete,
                            const std::vector<int> &sortiert)
{
    QJsonArray g;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    for (const std::string &k : gebiete)
        g.append(QJsonObject{{"kuerzel", q(k)}, {"name", q(gebietsname(k))}, {"null", nullErlaubt(k, t, regeln)}});
    o["gebiete"] = g;
    o["punkteMax"] = kPunkteMax;
    const std::vector<int> folge = vortragsfolge(t, r);
    o["folge"] = alsJson(folge.size() == r.startnummern.size() ? folge : sortiert);
}

static QJsonValue bogenstand(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen *b, const std::vector<std::string> &gebiete)
{
    if (!b || b->freigabeId != f.id)
        return {};
    QJsonObject o{{"revision", b->revision},
                  {"werte", alsJson(b->werte)},
                  {"abgesendet", b->abgesendet},
                  {"korrektur", b->korrektur},
                  {"fest", alsJson(b->fest)},
                  {"wdsf", b->wdsfPruefsumme},
                  {"verworfen", b->verworfen},
                  {"fertig", fertigeTaenze(v, f, b->werte, b->lifts)},
                  {"lifts", alsJson(b->lifts)}};
    if (!gebiete.empty() && b->gebiete == gebiete)
        o["punkte"] = alsJson(b->punkte);
    return o;
}

static void ergaenzeBogenrunde(QJsonObject &o, const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const Turnier &t, const Runde &r)
{
    const Veranstaltung &v = s.veranstaltung;
    std::vector<int> sortiert = r.startnummern;
    std::sort(sortiert.begin(), sortiert.end());
    ergaenzeRegeln(o, v, f, r);
    o["unterschrift"] = true;
    o["taenze"] = tanzliste(v, f, t, r, sortiert);
    const std::vector<std::string> gebiete = gebieteVon(v, f, wertungsrichterId);
    if (gebiete.empty()) { // mit Punkten je Gebiet braucht niemand eine zweite Gedächtnisstütze
        o["merkpunkte"] = true;
        // Der Wertungsrichter darf Vorgemerkte auf einmal ankreuzen, auch bei der WDSF: 7.7 verbietet nur, dass sie von selbst
        // zu Kreuzen werden (Auslegung, Entscheidung des Nutzers 2027-01-01). Im Battle entscheidet jede Paarung für sich.
        if (!istPlatzierungsrunde(r) && !r.begegnungen)
            o["merkKreuze"] = true;
    } else {
        ergaenzeGebiete(o, v, t, r, gebiete, sortiert);
    }
    o["bogen"] = bogenstand(v, f, s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId), gebiete);
}

QJsonObject rundeFuerGeraet(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const Uhrabfrage &uhr)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(s.veranstaltung, f, &t);
    QJsonObject o{{"freigabe", f.id},
                  {"turnierId", f.turnierId},
                  {"runde", f.rundenIndex},
                  {"passt", f.passt},
                  {"rundeFertig", rundeFertig(s, f.turnierId, f.rundenIndex, wertungsrichterId)},
                  {"startnummern", alsJson(f.startnummern)}};
    if (!f.passt || !r)
        return o;
    setzeNamen(o, s.veranstaltung, *t, f.rundenIndex);
    if (istAjs(f))
        ergaenzeAjs(o, s, f, wertungsrichterId, *t, *r, uhr);
    else
        ergaenzeBogenrunde(o, s, f, wertungsrichterId, *t, *r);
    return o;
}

QJsonArray rundenFuerGeraet(const DigiStand &s, int wertungsrichterId, const QString &geraet, const Uhrabfrage &uhr)
{
    QJsonArray runden;
    for (const DigiFreigabe &f : s.freigaben) {
        if (spalte(f.wertungsrichterIds, wertungsrichterId) < 0 || wertetNicht(findeRunde(s.veranstaltung, f), wertungsrichterId))
            continue;
        QJsonObject r = rundeFuerGeraet(s, f, wertungsrichterId, uhr);
        // Stammt der Stand von diesem Gerät? Sonst hat ein anderes weitergewertet
        // (Tausch), und dessen Stand geht älteren Eingaben von hier vor.
        if (const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz); b && r["bogen"].isObject()) {
            QJsonObject o = r["bogen"].toObject();
            o["eigen"] = b->geraet == geraet;
            r["bogen"] = o;
        }
        runden.append(r);
    }
    return runden;
}

QJsonArray wdsfPruefsummen(const DigiStand &s, int wertungsrichterId)
{
    std::map<std::pair<int, int>, int> summen;
    for (const auto &[schluessel, b] : s.boegen)
        if (b.wertungsrichterId == wertungsrichterId && b.abgesendet && b.wdsfPruefsumme >= 0)
            summen[{b.turnierId, b.rundenIndex}] = b.wdsfPruefsumme;
    QJsonArray pruefsummen;
    for (const auto &[ort, zahl] : summen) {
        const Turnier *t = findeTurnier(s.veranstaltung, ort.first);
        if (!t || ort.second < 0 || static_cast<std::size_t>(ort.second) >= t->runden.size())
            continue;
        QJsonObject o{{"turnierId", ort.first}, {"runde", ort.second}, {"zahl", zahl}};
        setzeNamen(o, s.veranstaltung, *t, ort.second);
        pruefsummen.append(o);
    }
    return pruefsummen;
}

namespace {
enum Rang { Begonnen, Korrektur, Offen, Geaendert, Erledigt, Keine };
}

static Rang rangDerFreigabe(const DigiFreigabe &f, const Turnier *t, const Runde *r, const DigiBogen *b, int wertungsrichterId)
{
    if (b && b->abgesendet)
        return Erledigt;
    if (!f.passt)
        return Geaendert;
    if (b && b->revision > 0)
        return b->korrektur ? Korrektur : Begonnen;
    if (r && !istAjsRunde(*r) && zettelErfasst(*t, *r, wertungsrichterId))
        return Erledigt; // vom Papier erfasst
    return Offen;
}

QString vorgabe(const DigiStand &s, int wertungsrichterId)
{
    QString id;
    Rang bester = Keine;
    for (const DigiFreigabe &f : s.freigaben) {
        const Turnier *t = nullptr;
        const Runde *r = findeRunde(s.veranstaltung, f, &t);
        if (spalte(f.wertungsrichterIds, wertungsrichterId) < 0 || wertetNicht(r, wertungsrichterId))
            continue;
        const Rang rang = rangDerFreigabe(f, t, r, s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz), wertungsrichterId);
        if (rang < bester || (rang == Erledigt && bester == Erledigt)) {
            bester = rang;
            id = f.id;
        }
    }
    return id;
}

} // namespace tz::digi

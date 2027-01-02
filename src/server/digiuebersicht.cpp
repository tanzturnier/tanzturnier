#include "digiuebersicht.h"
#include "digibogen.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"
#include "monitorfolge.h"

#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz::digi {

// --- Alle Bögen da? --------------------------------------------------------------------------------------------

static void zaehle(const DigiBogen *b, DigiRundenstand *stand)
{
    ++stand->eingeteilt;
    if (b && b->abgesendet && b->uebernommen)
        ++stand->da;
}

static void pruefeAjsTanz(const DigiStand &s, const DigiFreigabe &f, const Runde &r, DigiRundenstand *stand)
{
    for (int wr : f.wertungsrichterIds) {
        if (ajsGruppeVon(r.ajs, wr) < 0 || wertetNicht(&r, wr))
            continue;
        const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wr, f.tanz);
        zaehle(b, stand);
        if (b && b->korrektur)
            stand->befunde << QSATZ("%1: Bogen von %2 ist zur Korrektur geöffnet.")
                                  .arg(q(f.taenze[static_cast<std::size_t>(f.tanz)]), wrText(s.veranstaltung, wr));
    }
}

static void pruefeBogen(const DigiStand &s, const DigiFreigabe &f, int wr, DigiRundenstand *stand)
{
    const Veranstaltung &v = s.veranstaltung;
    const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wr);
    zaehle(b, stand);
    if (!b)
        return;
    if (b->warnungBestaetigt)
        stand->befunde << QSATZ("%1: %2 statt Vorgabe (bestätigt).").arg(wrText(v, wr), rundenText(v, f.turnierId, f.rundenIndex));
    if (b->korrektur)
        stand->befunde << QSATZ("%1: Bogen ist zur Korrektur geöffnet.").arg(wrText(v, wr));
    if (!b->abgesendet || b->werte.empty())
        return;
    const std::vector<std::string> g = gebieteVon(v, f, wr);
    if (g.empty())
        return;
    for (const QString &x : punktBefunde(v, f, g, b->gebiete == g ? b->punkte : std::vector<std::vector<int>>{}, b->werte[0]))
        stand->befunde << QSATZ("%1: %2").arg(wrText(v, wr), x);
}

// Lift (F I 6.7.2), auch vom Papier: ab der Mehrheit der Wertungsrichter muss disqualifiziert werden.
static void zaehleLifts(const DigiFreigabe &f, const Runde &r, DigiRundenstand *stand)
{
    if (r.einzelvortrag)
        return;
    const int gericht = static_cast<int>(f.wertungsrichterIds.size());
    for (const std::string &tanz : f.taenze)
        for (int nr : f.startnummern) {
            const auto k = std::count_if(r.lifts.begin(), r.lifts.end(), [&](const Liftwertung &l) { return l.startnummer == nr && l.tanz == tanz; });
            if (!k)
                continue;
            stand->befunde << (2 * k > gericht ? QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift. Disqualifikation Pflicht (TSO F I 6.7.2).")
                                               : QSATZ("%1, Nr. %2: %3 von %4 Wertungsrichtern werten Lift."))
                                  .arg(q(tanz)).arg(nr).arg(k).arg(gericht);
        }
}

static bool nullPunkte(const DigiBogen *b, const Wrgruppe &g, std::size_t starter)
{
    return b && b->abgesendet && b->gebiete == g.gebiete
           && std::any_of(b->punkte.begin(), b->punkte.end(), [&](const auto &z) { return starter < z.size() && z[starter] == 0; });
}

// Lift-Verstoß (G I 17.6): die Mehrzahl der Wertungsrichter einer Gruppe gibt 0 Punkte in TQ.
static void zaehleNullInTq(const DigiStand &s, const DigiFreigabe &f, const Runde &r, DigiRundenstand *stand)
{
    for (const Wrgruppe &g : r.wrGruppen)
        for (std::size_t i = 0; i < f.startnummern.size(); ++i) {
            const auto null = std::count_if(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(),
                                            [&](int wr) { return nullPunkte(s.bogen(f.turnierId, f.rundenIndex, wr), g, i); });
            if (2 * null > static_cast<int>(g.wertungsrichterIds.size()))
                stand->befunde << QSATZ("Nr. %1: %2 von %3 Wertungsrichtern geben 0 Punkte in TQ (Lift). Disqualifikation prüfen (TSO G 17.6).")
                                      .arg(f.startnummern[i]).arg(null).arg(g.wertungsrichterIds.size());
        }
}

DigiRundenstand rundenstand(const DigiStand &s, int turnierId, int rundenIndex)
{
    DigiRundenstand stand;
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(s.veranstaltung, turnierId, rundenIndex, &t);
    if (!r)
        return stand;
    const int erwartet = istAjsRunde(*r) ? static_cast<int>(effektiveTaenze(*t, *r).size()) : 1;
    int freigaben = 0;
    for (const DigiFreigabe &f : s.freigaben) {
        if (f.turnierId != turnierId || f.rundenIndex != rundenIndex || !f.passt)
            continue;
        ++freigaben;
        if (istAjs(f)) {
            pruefeAjsTanz(s, f, *r, &stand);
            continue;
        }
        for (int wr : f.wertungsrichterIds)
            pruefeBogen(s, f, wr, &stand);
        zaehleLifts(f, *r, &stand);
        zaehleNullInTq(s, f, *r, &stand);
    }
    stand.freigegeben = freigaben == erwartet && freigaben > 0;
    stand.alleDa = stand.freigegeben && stand.eingeteilt > 0 && stand.da == stand.eingeteilt;
    return stand;
}

// --- Runden und Geräte -----------------------------------------------------------------------------------------

static QJsonObject rundenzeile(const DigiStand &s, const Turnier &t, int i)
{
    const Runde &r = t.runden[static_cast<std::size_t>(i)];
    QString freigabeId;
    bool passt = true;
    for (const DigiFreigabe &f : s.freigaben)
        if (f.turnierId == t.id && f.rundenIndex == i) {
            freigabeId = f.id;
            passt = f.passt;
        }
    QJsonObject o{{"turnierId", t.id},
                  {"turnier", q(turnierTitel(t))},
                  {"runde", i},
                  {"rundenName", q(rundenName(t, i))},
                  {"art", erfassungsartKennung(erfassungsart(r))},
                  {"paare", static_cast<int>(r.startnummern.size())},
                  {"digital", r.eingabe == Eingabeweg::Digital},
                  {"freigabe", freigabeId.isEmpty() ? QJsonValue() : QJsonValue(freigabeId)},
                  {"passt", passt},
                  {"pins", s.pinTurniere.contains(t.id)}};
    // Starterbezeichnung (Schritt 8) nur, wenn sie von „Paare“ abweicht:
    // die Nutzlast für Einzel bleibt unverändert. Die Seite setzt den
    // Text über textContent ein (stammt aus einer Regeldatei).
    if (const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(s.veranstaltung, t)); !b.standard())
        o["starter"] = q(b.mehrzahl);
    return o;
}

QJsonArray rundenUebersicht(const DigiStand &s)
{
    QJsonArray a;
    for (const Turnier &t : s.veranstaltung.turniere)
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
            a.append(rundenzeile(s, t, i));
    return a;
}

void ergaenzeBogenstatus(QJsonObject &o, const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId)
{
    const Veranstaltung &v = s.veranstaltung;
    const DigiBogen *b = s.bogen(f.turnierId, f.rundenIndex, wertungsrichterId, f.tanz);
    if (istAjs(f)) {
        const int fehlend = b ? fehlendeAjsWerte(v, f, *b) : static_cast<int>(f.startnummern.size()) * ajsVorgabe(v, f, wertungsrichterId).werte;
        o["fertig"] = b && fehlend == 0;
        o["fehlend"] = fehlend;
        o["pruefsumme"] = b ? b->pruefsumme : QString();
        o["kurz"] = b ? kurzePruefsumme(b->pruefsumme) : QString();
    } else {
        o["fertig"] = b ? fertigeTaenze(v, f, b->werte, b->lifts) : 0;
        o["taenze"] = static_cast<int>(f.taenze.size());
    }
    o["abgesendet"] = b && b->abgesendet;
    o["uebernommen"] = b && b->uebernommen;
    o["wdsf"] = b ? b->wdsfPruefsumme : -1;
    o["unterschrieben"] = b && !b->unterschrift.empty();
    o["verworfen"] = b ? b->verworfen : 0;
    o["warnungBestaetigt"] = b && b->abgesendet && b->warnungBestaetigt;
}

QJsonObject freigabestatus(const Veranstaltung &v, const DigiFreigabe &f)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, f, &t);
    const bool ajs = istAjs(f);
    return QJsonObject{{"id", f.id},
                       {"turnierId", f.turnierId},
                       {"turnier", t ? q(turnierTitel(*t)) : QString()},
                       {"runde", f.rundenIndex},
                       {"rundenName", t && f.passt ? q(rundenName(*t, f.rundenIndex)) : QString()},
                       {"art", ajs ? "ajs" : (istEndrunde(v, f) ? "plaetze" : "kreuze")},
                       {"tanz", f.tanz},
                       {"tanzName", ajs && f.tanz < static_cast<int>(f.taenze.size()) ? q(f.taenze[static_cast<std::size_t>(f.tanz)]) : QString()},
                       {"dauer", ajs && r && f.passt ? ajsMusikdauer(*r, f.tanz) : 0},
                       {"passt", f.passt}};
}

// --- Anmelden --------------------------------------------------------------------------------------------------

// Runden können ein eigenes Wertungsgericht haben.
static bool wertetHier(const Turnier &t, int wertungsrichterId)
{
    return spalte(t.wertungsrichterIds, wertungsrichterId) >= 0
           || std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) { return spalte(effektiveWertungsrichter(t, r), wertungsrichterId) >= 0; });
}

std::vector<const Turnier *> pinfreieTurniere(const DigiStand &s, int wertungsrichterId)
{
    std::vector<const Turnier *> liste;
    for (const Turnier &t : s.veranstaltung.turniere) {
        if (!s.pinTurniere.contains(t.id))
            continue;
        const Turnierzustand z = turnierstand(t).zustand;
        if (z == Turnierzustand::Abgeschlossen || z == Turnierzustand::Ausgefallen)
            continue;
        if (!wertungsrichterId || wertetHier(t, wertungsrichterId))
            liste.push_back(&t);
    }
    return liste;
}

QJsonArray offeneTurniere(const DigiStand &s)
{
    QJsonArray a;
    for (const Turnier *t : pinfreieTurniere(s)) {
        QString flaeche;
        for (const Flaeche &f : s.veranstaltung.flaechen)
            if (f.id == t->flaecheId)
                flaeche = q(f.halle.empty() ? f.kuerzel : f.kuerzel.empty() ? f.halle : f.halle + " · " + f.kuerzel);
        a.append(QJsonObject{{"id", t->id}, {"name", q(turnierTitel(*t))}, {"flaeche", flaeche}});
    }
    return a;
}

bool bereit(const DigiStand &s, int wertungsrichterId)
{
    const auto zuWerten = [&](const DigiFreigabe &f) {
        return f.passt && spalte(f.wertungsrichterIds, wertungsrichterId) >= 0 && !wertetNicht(findeRunde(s.veranstaltung, f), wertungsrichterId)
               && !rundeFertig(s, f.turnierId, f.rundenIndex, wertungsrichterId);
    };
    for (const Turnier *t : pinfreieTurniere(s, wertungsrichterId)) {
        bool freigegeben = false;
        for (const DigiFreigabe &f : s.freigaben) {
            if (f.turnierId != t->id)
                continue;
            freigegeben = true;
            if (zuWerten(f))
                return true;
        }
        if (!freigegeben)
            return true;
    }
    return false;
}

} // namespace tz::digi

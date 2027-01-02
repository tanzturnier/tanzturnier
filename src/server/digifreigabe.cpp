#include "digifreigabe.h"
#include "digibogen.h"
#include "digihilfen.h"
#include "digiregeln.h"
#include "digitexte.h"

#include "kern/ajs.h"
#include "kern/phasenstand.h"
#include "kern/qsatz.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz::digi {

DigiFreigabe neueFreigabe(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, turnierId, rundenIndex, &t);
    DigiFreigabe neu;
    neu.turnierId = turnierId;
    neu.rundenIndex = rundenIndex;
    neu.startnummern = r->startnummern;
    neu.taenze = effektiveTaenze(*t, *r);
    neu.wertungsrichterIds = effektiveWertungsrichter(*t, *r);
    neu.tanz = tanz;
    neu.ajsAbdruck = digiAjsAbdruck(*r);
    neu.bausteinAbdruck = schnappschussText(r->schnappschuss);
    return neu;
}

Abloesung loeseAb(DigiStand &s, const DigiFreigabe &neu)
{
    Abloesung a;
    for (int i = 0; i < s.freigaben.size();) {
        const DigiFreigabe &f = s.freigaben[i];
        if (f.turnierId != neu.turnierId || f.rundenIndex != neu.rundenIndex) {
            ++i;
            continue;
        }
        const bool passend = f.passt && passtNoch(s.veranstaltung, f);
        if (passend && f.tanz == neu.tanz) {
            a.schonFrei = f.id;
            return a;
        }
        if (passend && (f.tanz < 0) == (neu.tanz < 0)) {
            ++i; // anderer Tanz derselben AJS-Runde
            continue;
        }
        if (f.tanz >= 0 && f.ajsAbdruck != neu.ajsAbdruck)
            a.geaendert.insert(f.tanz);
        a.eintraege.append({QStringLiteral("freigabe_ersetzt"),
                            QSATZ("%1: Freigabe %2 ersetzt, die Runde wurde geändert").arg(rundenText(s.veranstaltung, neu.turnierId, neu.rundenIndex), f.id),
                            rundenDaten(s.veranstaltung, neu.turnierId, neu.rundenIndex, f.id)});
        s.freigaben.removeAt(i);
    }
    return a;
}

// Kreuze oder Plätze, noch nicht abgesendet: Solche Bögen wachsen mit der Runde mit.
static bool offenerBogen(const DigiBogen &b, const DigiFreigabe &neu)
{
    return neu.tanz < 0 && b.tanz < 0 && !b.abgesendet;
}

static void oeffneNeu(DigiBogen &b)
{
    b.fest.clear();
    b.unterschrift.clear();
    ++b.revision;
}

// Nur Paare dazugekommen (z. B. eins, das auf dem Bogen fehlte): Der offene Bogen wächst mit,
// die bisherigen Wertungen bleiben, zu bestätigen ist neu.
static bool ergaenzePaare(DigiBogen &b, const DigiFreigabe &neu)
{
    if (!offenerBogen(b, neu) || b.taenze != neu.taenze || b.startnummern.size() >= neu.startnummern.size()
        || std::any_of(b.startnummern.begin(), b.startnummern.end(), [&](int nr) { return spalte(neu.startnummern, nr) < 0; }))
        return false;
    const auto erweitere = [&](std::vector<std::vector<int>> &zeilen, int leer) {
        for (auto &z : zeilen) {
            std::vector<int> n(neu.startnummern.size(), leer);
            for (std::size_t s = 0; s < z.size() && s < b.startnummern.size(); ++s)
                n[static_cast<std::size_t>(spalte(neu.startnummern, b.startnummern[s]))] = z[s];
            z = std::move(n);
        }
    };
    erweitere(b.werte, 0);
    erweitere(b.punkte, -1);
    b.startnummern = neu.startnummern;
    oeffneNeu(b);
    return true;
}

// Ein Tanz fällt weg oder kommt wieder dazu (WDSF): Was für die übrigen Tänze gewertet ist, bleibt; zu bestätigen ist neu.
// Punkte je Gebiet und Lifts hängen an der Stelle des Tanzes und gibt es dort nicht.
static bool passeTaenzeAn(DigiBogen &b, const DigiFreigabe &neu)
{
    const auto stelle = [&](const std::string &tanz) { return std::find(b.taenze.begin(), b.taenze.end(), tanz); };
    if (!offenerBogen(b, neu) || b.taenze == neu.taenze || b.startnummern != neu.startnummern || b.werte.size() != b.taenze.size()
        || !b.punkte.empty() || !b.lifts.empty()
        || std::none_of(neu.taenze.begin(), neu.taenze.end(), [&](const std::string &x) { return stelle(x) != b.taenze.end(); }))
        return false;
    std::vector<std::vector<int>> werte;
    for (const std::string &x : neu.taenze) {
        const auto alt = stelle(x);
        werte.push_back(alt == b.taenze.end() ? std::vector<int>(neu.startnummern.size(), 0) : b.werte[static_cast<std::size_t>(alt - b.taenze.begin())]);
    }
    b.werte = std::move(werte);
    b.taenze = neu.taenze;
    oeffneNeu(b);
    return true;
}

static Protokolleintrag angepasst(const Veranstaltung &v, const DigiFreigabe &neu, const DigiBogen &b, const QString &vorlage)
{
    QJsonObject d = rundenDaten(v, neu.turnierId, neu.rundenIndex, neu.id);
    d["wertungsrichterId"] = b.wertungsrichterId;
    d["werte"] = alsJson(b.werte);
    return {QStringLiteral("bogen_angepasst"), vorlage.arg(rundenText(v, neu.turnierId, neu.rundenIndex), wrText(v, b.wertungsrichterId)), d};
}

static Protokolleintrag verworfen(const Veranstaltung &v, const DigiBogen &b)
{
    QJsonObject d = rundenDaten(v, b.turnierId, b.rundenIndex, b.freigabeId);
    d["wertungsrichterId"] = b.wertungsrichterId;
    d["startnummern"] = alsJson(b.startnummern);
    d["werte"] = alsJson(b.werte);
    if (b.tanz >= 0) {
        d["tanz"] = b.tanz;
        d["werte2"] = alsJson(b.werte2);
    }
    d["revision"] = b.revision;
    d["abgesendet"] = b.abgesendet;
    return {QStringLiteral("bogen_verworfen"),
            starterSatz(v, findeTurnier(v, b.turnierId),
                        QSATZ("%1, %2: Bogen (Rev. %3) verworfen, Paare, Tänze oder Wertungsverfahren der "
                           "Runde geändert"))
                .arg(rundenText(v, b.turnierId, b.rundenIndex), wrText(v, b.wertungsrichterId))
                .arg(b.revision),
            d};
}

QList<Protokolleintrag> uebernimmBoegen(DigiStand &s, const DigiFreigabe &neu, const std::set<int> &geaenderteTaenze)
{
    QList<Protokolleintrag> eintraege;
    for (auto it = s.boegen.begin(); it != s.boegen.end();) {
        DigiBogen &b = it->second;
        if (b.turnierId != neu.turnierId || b.rundenIndex != neu.rundenIndex) {
            ++it;
            continue;
        }
        if (ergaenzePaare(b, neu))
            eintraege.append(angepasst(s.veranstaltung, neu, b, QSATZ("%1, %2: Bogen an die geänderte Paarliste angepasst")));
        else if (passeTaenzeAn(b, neu))
            eintraege.append(angepasst(s.veranstaltung, neu, b, QSATZ("%1, %2: Bogen an die geänderten Tänze angepasst")));
        const bool geaendert = geaenderteTaenze.count(b.tanz) > 0;
        if (b.tanz != neu.tanz && (b.tanz < 0) == (neu.tanz < 0) && !geaendert) {
            ++it; // anderer Tanz derselben AJS-Runde
            continue;
        }
        if (b.tanz == neu.tanz && b.startnummern == neu.startnummern && b.taenze == neu.taenze && b.ajsAbdruck == neu.ajsAbdruck && !geaendert) {
            b.freigabeId = neu.id;
            ++it;
            continue;
        }
        eintraege.append(verworfen(s.veranstaltung, b));
        it = s.boegen.erase(it);
    }
    return eintraege;
}

Protokolleintrag freigabeEintrag(const Veranstaltung &v, const DigiFreigabe &neu)
{
    const Turnier *t = nullptr;
    const Runde *r = findeRunde(v, neu, &t);
    const QString runde = rundenText(v, neu.turnierId, neu.rundenIndex);
    QJsonObject d = rundenDaten(v, neu.turnierId, neu.rundenIndex, neu.id);
    d["startnummern"] = alsJson(neu.startnummern);
    d["taenze"] = alsJson(neu.taenze);
    d["wertungsrichter"] = alsJson(neu.wertungsrichterIds);
    if (!istAjsRunde(*r))
        return {QStringLiteral("freigabe"),
                starterSatz(v, t, QSATZ("%1 freigegeben (%2 Paare, %3 Tänze, %4 Wertungsrichter)"))
                    .arg(runde)
                    .arg(neu.startnummern.size())
                    .arg(neu.taenze.size())
                    .arg(neu.wertungsrichterIds.size()),
                d};
    d["tanz"] = neu.tanz;
    d["verfahren"] = q(r->ajs.regeln.verfahren);
    d["fassung"] = q(r->ajs.regeln.fassung);
    return {QStringLiteral("freigabe"),
            starterSatz(v, t, QSATZ("%1: %2 freigegeben (AJS %3, %4 Paare, %5 Wertungsrichter)"))
                .arg(runde, q(neu.taenze[static_cast<std::size_t>(neu.tanz)]), q(r->ajs.regeln.fassung))
                .arg(neu.startnummern.size())
                .arg(neu.wertungsrichterIds.size()),
            d};
}

} // namespace tz::digi

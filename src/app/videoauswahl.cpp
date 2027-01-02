#include "videoauswahl.h"

#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <cstddef>

namespace tz {

namespace {

bool laeuft(const Turnier &t) { return turnierstand(t).zustand == Turnierzustand::Laeuft; }

// Auftrittsfolge; leer, wenn in diesem Tanz alle zugleich tanzen.
std::vector<int> auftrittsfolge(const Turnier &t, const Runde &r, int tanz)
{
    if (!r.einzelvortrag)
        return solofolge(t, r, tanz);
    const std::vector<int> folge = startfolge(t, r);
    return folge.size() == r.startnummern.size() ? folge : std::vector<int>();
}

} // namespace

std::vector<int> videoPaare(const Veranstaltung &v, const Turnier &t, const Runde *r, int tanz)
{
    std::vector<int> nummern;
    if (r)
        nummern = r->startnummern;
    else
        for (const Meldung &m : t.meldungen)
            if (startet(m))
                nummern.push_back(m.startnummer);
    std::sort(nummern.begin(), nummern.end());
    std::vector<int> folge;
    if (r)
        folge = auftrittsfolge(t, *r, tanz);
    if (!folge.empty()) {
        // Wer ausgefallen ist, steht nicht in der Solofolge und bleibt hinten wählbar.
        std::vector<int> geordnet = folge;
        for (int nr : nummern)
            if (std::find(folge.begin(), folge.end(), nr) == folge.end())
                geordnet.push_back(nr);
        nummern = geordnet;
    }
    std::erase_if(nummern, [&](int nr) {
        const Starter *st = starterMitNummer(v, t, nr);
        return st && st->gesperrt;
    });
    return nummern;
}

std::vector<int> videoOffizielle(const Veranstaltung &v, const Turnier &t, const Runde *r)
{
    std::vector<int> ids;
    const auto dazu = [&](int id) {
        if (id > 0 && std::find(ids.begin(), ids.end(), id) == ids.end() && findeFunktionaer(v, id))
            ids.push_back(id);
    };
    dazu(t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        dazu(id);
    dazu(t.rollen.chairmanId);
    for (const std::vector<int> *rolle : {&t.rollen.protokollIds, &t.rollen.musikIds})
        for (int id : *rolle)
            dazu(id);
    for (int id : r ? effektiveWertungsrichter(t, *r) : t.wertungsrichterIds)
        if (findeWertungsrichter(v, id))
            ids.push_back(-id);
    return ids;
}

Videoplaetze videoPlaetze(const Veranstaltung &v, const Turnier &t)
{
    Videoplaetze aus;
    if (!videoErgebnisSteht(v, t))
        return aus;
    const OeffentlicheFassung fassung(v); // der Index muss zu baueVideoszene passen
    const Turnierendstand stand = endstandDesTurniers(fassung.v(), fassung.turnier(t));
    bool gefunden = false;
    for (std::size_t i = stand.ergebnis.zeilen.size(); i-- > 0;) {
        const Ergebniszeile &z = stand.ergebnis.zeilen[i];
        if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
            continue;
        if (!gefunden && gehoertZurSiegerehrung(stand, z)) {
            aus.vorgabe = static_cast<int>(aus.liste.size());
            gefunden = true;
        }
        aus.liste << Videoplatz{static_cast<int>(i), QString::fromStdString(platzText(z.platz)),
                                videoStarterName(fassung.v(), *stand.getanzt, z.startnummer)};
    }
    return aus;
}

int vorgabeRunde(const Turnier &t)
{
    const int n = static_cast<int>(t.runden.size());
    return t.ablauf.runde >= 0 && t.ablauf.runde < n ? t.ablauf.runde : n - 1;
}

int laufendeRunde(const Turnier &t)
{
    const int r = t.ablauf.zustand == Ablaufzustand::Unbestimmt || t.ablauf.runde < 0 ? static_cast<int>(t.runden.size()) - 1 : t.ablauf.runde;
    return r >= 0 && r < static_cast<int>(t.runden.size()) ? r : -1;
}

int anderesLaufendesTurnier(const Veranstaltung &v, const Turnier &gewaehlt, const std::function<bool(const Turnier &)> &passt)
{
    if (laeuft(gewaehlt))
        return -1;
    int sonst = -1;
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        if (!laeuft(v.turniere[i]))
            continue;
        if (passt(v.turniere[i]))
            return static_cast<int>(i); // auf der gefilterten Fläche zuerst
        if (sonst < 0)
            sonst = static_cast<int>(i);
    }
    return sonst;
}

Tafelstand tafelstand(const Veranstaltung &v, int turnierId, int runde)
{
    using Art = Tafelstand::Art;
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [turnierId](const Turnier &t) { return t.id == turnierId; });
    if (it == v.turniere.end())
        return {Art::TurnierWeg, {}};
    if (laeuft(*it)) {
        const int r = laufendeRunde(*it);
        return r >= 0 && r != runde ? Tafelstand{Art::AndereRunde, videoRundenName(v, *it, r)} : Tafelstand();
    }
    const auto anderes = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.flaecheId == it->flaecheId && laeuft(x); });
    if (anderes != v.turniere.end())
        return {Art::AnderesTurnier, videoTurnierName(*anderes)};
    return turnierstand(*it).zustand == Turnierzustand::Abgeschlossen ? Tafelstand{Art::Beendet, {}} : Tafelstand();
}

} // namespace tz

// Geführter Ablauf: was vor „Weiter“ noch fehlt (kern/ablauf.h).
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
#include <optional>
#include <set>

namespace tz {

using namespace ablauf_intern;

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

namespace {

// Was `h` schon an Stand und Zahlen trägt, bleibt; `rest` nur, wenn noch nichts Kürzeres darin steht.
Hindernis mitGrund(Hindernis h, Hindernisart art, std::string text)
{
    h.art = art;
    h.text = std::move(text);
    if (h.rest.empty())
        h.rest = h.text;
    return h;
}

Hindernis wartet(std::string text, const Hindernis &h = {}) { return mitGrund(h, Hindernisart::Wartet, std::move(text)); }
Hindernis blockiert(std::string text, const Hindernis &h = {}) { return mitGrund(h, Hindernisart::Blockiert, std::move(text)); }

// Solange nichts gewertet ist, lässt sich das Gericht noch ergänzen; danach hält es nicht mehr auf.
bool zuWenigeVorErsterWertung(const Turnier &t)
{
    return !wertungsgerichtGesperrt(t) && t.wertungsrichterIds.size() < static_cast<std::size_t>(kMindestWertungsrichter);
}

Hindernis hindernisPruefung(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    if (const auto l = starthindernisse(v, t, k); !l.empty())
        return l.front().art == Hindernisart::Wartet ? wartet(l.front().text) : blockiert(l.front().text);
    Hindernis h;
    switch (verbandDesTurniers(t)) {
    case Verband::DTV: h.stand = satz("Wertungsrichter, Tänze und Turnierleiter sind festgelegt"); break;
    case Verband::WDSF: h.stand = satz("Wertungsrichter, Tänze und Chairperson sind festgelegt"); break;
    case Verband::TAF: h.stand = satz("Wertungsrichter, Tänze und Supervisor sind festgelegt"); break;
    }
    return h;
}

Hindernis hindernisCheckin(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    Hindernis h;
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
        return blockiert(satz("Weniger als zwei gemeldete Paare."), h);
    if (const auto w = wrZahlHindernis(v, t, k)) // nach der Prüfung geändert
        return blockiert(w->text, h);
    if (!rundenOhneCheckin(t) && static_cast<int>(nummernErsteRunde(t, annahmen().nurAnwesendeInErsteRunde).size()) < mindestens) {
        if (mindestens == 1)
            return wartet(satz("%1 – mindestens ein anwesendes Paar nötig.", h.stand), h);
        h.rest = satz("Mindestens zwei anwesende Paare nötig.");
        return wartet(satz("%1 – mindestens zwei anwesende Paare nötig.", h.stand), h);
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

// Zugeloste Partner: ohne passende Losung geht es nicht in die Wertung. Ist auf einer der Seiten schon
// gewertet, lässt sich nicht mehr neu losen; dann hält es nicht auf.
std::optional<Hindernis> partnerHindernis(const Veranstaltung &v, const Turnier &t, const Runde &r, int ri)
{
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    if (!mitPartnerlosung(t, regeln))
        return std::nullopt;
    const int ti = static_cast<int>(std::find_if(v.turniere.begin(), v.turniere.end(), [&t](const Turnier &x) { return x.id == t.id; }) - v.turniere.begin());
    if (partnerrundeGewertet(v, ti, ri, regeln))
        return std::nullopt;
    if (r.partner.empty())
        return wartet(satz("Die Partner sind noch nicht gelost."));
    if (!partnerlosungPasst(v, ti, ri, regeln))
        return blockiert(satz("Die Partner passen nicht mehr zu den Antretenden, bitte neu losen."));
    return std::nullopt;
}

// Die Losung der Runde steht aus oder passt (`passt`) nicht mehr zum Feld.
std::optional<Hindernis> losungHindernis(const Turnier &t, const Runde &r, bool (*passt)(const Turnier &, const Runde &), const std::string &unpassend)
{
    if (losungFehlt(t, r))
        return wartet(ausstehendeLosung(t, r));
    if (hatAuslosung(r) && !passt(t, r))
        return blockiert(unpassend);
    return std::nullopt;
}

std::optional<Hindernis> auslosungHindernis(const Turnier &t, const Runde &r)
{
    if (istKreuzrunde(r)) {
        if (r.zuQualifizieren <= 0)
            return wartet(satz("Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht."));
        if (r.zuQualifizieren >= static_cast<int>(r.startnummern.size()))
            return blockiert(satz("Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht."));
        return losungHindernis(t, r, auslosungPasst, satz("Die Auslosung passt nicht zum Starterfeld."));
    }
    // Vorträge: die Startfolge wird auch in Platzierungsrunden gelost.
    if (r.einzelvortrag)
        return losungHindernis(t, r, auslosungPasst, satz("Die Startfolge passt nicht zum Starterfeld."));
    // Finale mit Solotänzen: je Solotanz eine geloste Startfolge.
    if (hatSolotaenze(t, r))
        return losungHindernis(t, r, solofolgenGelost, satz("Die Startfolge der Solotänze passt nicht zum Starterfeld."));
    if (istDuellfinale(r))
        return losungHindernis(t, r, duelleGelost, satz("Die Auslosung der Duelle passt nicht zum Starterfeld."));
    return std::nullopt;
}

std::string losungsstand(const Turnier &t, const Runde &r)
{
    if (hatAuslosung(r))
        return r.einzelvortrag       ? satz("Startfolge liegt vor")
               : hatSolotaenze(t, r) ? satz("Startfolge der Solotänze liegt vor")
                                     : satz("Auslosung liegt vor");
    return istAuswahlrunde(r) || !ausstehendeLosung(t, r).empty() ? satz("Noch nicht ausgelost") : satz("Keine Auslosung nötig");
}

Hindernis hindernisRundenermittlung(const Veranstaltung &v, const Turnier &t, const Runde *r, int ri)
{
    if (!r)
        return blockiert(satz("Die Runde ist noch nicht angelegt."));
    if (zuWenigeVorErsterWertung(t))
        return blockiert(satz("Es braucht mindestens drei Wertungsrichter."));
    if (effektiveTaenze(t, *r).empty())
        return blockiert(satz("Die Runde hat keine Tänze."));
    if (effektiveWertungsrichter(t, *r).empty())
        return blockiert(satz("Die Runde hat keine Wertungsrichter."));
    if (const auto x = partnerHindernis(v, t, *r, ri))
        return *x;
    if (const auto x = auslosungHindernis(t, *r))
        return *x;
    if (const std::string m = wrGruppenHindernis(t, *r); !m.empty() && !(gruppenUngelost(*r) && rundenOhneCheckin(t))) // bei Gleichstand nennt das Ergebnis sie als Hinweis
        return wartet(m);
    Hindernis h;
    h.stand = losungsstand(t, *r);
    return h;
}

struct Zettelzahl {
    std::size_t ist = 0;
    std::size_t soll = 0;
    Zaehlung was = Zaehlung::Zettel;
};

void zeigeZahl(Hindernis &h, const Zettelzahl &z)
{
    h.einheit = z.was == Zaehlung::Kreuzsummen ? Hindernis::Einheit::Kreuzsummen
                : z.was == Zaehlung::Taenze    ? Hindernis::Einheit::Taenze
                                               : Hindernis::Einheit::Zettel;
    h.ist = z.ist;
    h.soll = z.soll;
}

Hindernis zettelOffen(Hindernis h, const Zettelzahl &z)
{
    zeigeZahl(h, z);
    const std::size_t offen = z.soll - z.ist;
    h.rest = satz("Noch %1 offen", offen);
    return wartet(satz("%1 erfasst – %2 %3 noch.", vonText(z.ist, z.soll, z.was), offen, (offen == 1 ? satz("fehlt") : satz("fehlen"))), h);
}

// Zettel (bei Eingabe nach jedem Tanz: Tänze), deren Kreuzzahl vom Soll abweicht.
std::ptrdiff_t abweichendeZettel(const Turnier &t, const Runde &r, const Zettelzahl &z)
{
    if (z.was != Zaehlung::Taenze) {
        const auto &ids = effektiveWertungsrichter(t, r);
        return std::count_if(ids.begin(), ids.end(), [&](int id) { return zettelzustand(t, r, id) == Zettelzustand::Abweichend; });
    }
    std::ptrdiff_t ab = 0;
    for (std::size_t d = 0; d < z.soll; ++d)
        ab += tanzzustand(t, r, static_cast<int>(d)) == Zettelzustand::Abweichend;
    return ab;
}

Hindernis kreuzwertung(Hindernis h, const Turnier &t, const Runde &r, int ri, const Zettelzahl &z)
{
    if (kreuzeOhneZettelstand(t, ri)) {
        h.stand.clear();
        h.soll = 0;
        return h;
    }
    if (r.startnummern.empty())
        return blockiert(satz("Die Runde hat keine Paare."), h);
    if (z.soll == 0)
        return blockiert(satz("Der Runde sind keine Wertungsrichter zugeteilt."), h);
    if (const std::string offen = kreuzrundeUnvollstaendig(t, r); !offen.empty())
        return z.was == Zaehlung::Kreuzsummen || z.ist >= z.soll ? wartet(offen, h) : zettelOffen(h, z);
    if (r.eingabeart == Eingabeart::Kreuzsumme && z.was == Zaehlung::Zettel && z.ist < z.soll) // falsche Summe, nicht bestätigt (G-A14)
        return zettelOffen(h, z);
    if (r.eingabeart == Eingabeart::Einzelkreuze)
        if (const auto ab = abweichendeZettel(t, r, z); ab > 0) {
            h.stand = satz("%1 · %2 davon mit abweichender Kreuzzahl", h.stand, ab);
            h.rest = satz("%1 davon mit abweichender Kreuzzahl", ab);
        }
    return h;
}

Hindernis ajsWertung(Hindernis h, const Veranstaltung &v, const Turnier &t, const Runde &r, int ri, Zettelzahl z)
{
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    const AjsZettelstand stand = ajsZettelstandDerRunde(t, r);
    z.ist = static_cast<std::size_t>(stand.ist);
    z.soll = static_cast<std::size_t>(stand.soll);
    zeigeZahl(h, z);
    if (e.auswertbar) {
        h.stand = satz("%1 erfasst", vonText(z.ist, z.soll, Zaehlung::Zettel));
        return h;
    }
    h.stand.clear(); // steht im Grund
    if (!e.vollstaendig) {
        if (const auto maengel = pruefeAjsFestlegung(t, r); !maengel.empty())
            return wartet(satz("AJS-Festlegung unvollständig: %1", maengel.front()), h);
        h.rest = satz("Offen: %1.", offeneAjsZettel(v, t, r));
        return wartet(satz("%1: %2 erfasst. Offen: %3.", rundenName(t, ri), vonText(z.ist, z.soll, Zaehlung::Zettel), offeneAjsZettel(v, t, r)), h);
    }
    if (const std::string m = zettelmaengelText(v, t, r); !m.empty())
        return blockiert(m, h); // mit der Kennung des Wertungsrichters
    return blockiert(e.fehler.empty() ? satz("%1: Wertungen unvollständig", rundenName(t, ri)) : e.fehler.front(), h);
}

Hindernis platzwertung(Hindernis h, const Veranstaltung &v, const Turnier &t, const Runde &r, const Zettelzahl &z)
{
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    if (e.auswertbar)
        return h;
    // Doppelte oder fehlende Plätze gleich nennen, nicht erst nach dem letzten Zettel.
    if (const std::string m = zettelmaengelText(v, t, r); !m.empty()) {
        const std::string text = satz("%1 erfasst. %2.", vonText(z.ist, z.soll, z.was), m);
        zeigeZahl(h, z);
        h.rest = m;
        return e.vollstaendig ? blockiert(text, h) : wartet(text, h);
    }
    if (!e.vollstaendig && erfassungsart(r) == Erfassungsart::Plaetze && z.ist < z.soll)
        return zettelOffen(h, z);
    if (!e.vollstaendig)
        return wartet(satz("Die Wertungen der Endrunde sind unvollständig."), h);
    return blockiert(e.fehler.empty() ? satz("Die Endrunde ist nicht auswertbar.") : e.fehler.front(), h);
}

Hindernis hindernisWertung(const Veranstaltung &v, const Turnier &t, const Runde *r, int ri)
{
    if (!r)
        return blockiert(satz("Die Runde ist noch nicht angelegt."));
    if (zuWenigeVorErsterWertung(t))
        return blockiert(satz("Es braucht mindestens drei Wertungsrichter."));
    Hindernis h;
    Zettelzahl z;
    zettelstand(t, *r, z.ist, z.soll, z.was);
    if (z.soll > 0 && (istKreuzrunde(*r) || erfassungsart(*r) == Erfassungsart::Plaetze || r->zettelstandBekannt || !r->erfassteZettel.empty()))
        h.stand = satz("%1 erfasst", vonText(z.ist, z.soll, z.was));
    if (!h.stand.empty())
        zeigeZahl(h, z);
    if (istKreuzrunde(*r))
        return kreuzwertung(h, t, *r, ri, z);
    if (istAjsRunde(*r)) // auch Zwischenrunden
        return ajsWertung(h, v, t, *r, ri, z);
    return platzwertung(h, v, t, *r, z);
}

// Der gewählte Schnitt ist durch gleiche Kreuze nicht möglich.
Hindernis schnittUnmoeglich(const Schnittanalyse &a, int schnitt)
{
    std::string andere; // Ausweg nennen: die nächste mögliche Zahl darüber, sonst die darunter
    for (const Schnittoption &o : a.optionen)
        if (o.zulaessigkeit != Zulaessigkeit::Unzulaessig) {
            andere = std::to_string(o.paare);
            if (o.paare > schnitt)
                break;
        }
    return blockiert(andere.empty() ? satz("%1 Paare sind wegen Kreuzgleichheit nicht möglich.", schnitt)
                                    : satz("%1 Paare sind wegen Kreuzgleichheit nicht möglich. Unter „Nächste Runde“ eine andere Zahl wählen, zum Beispiel %2.",
                                           schnitt, andere));
}

std::optional<Hindernis> schnittUnzulaessig(const Schnittanalyse &a, int schnitt)
{
    if (schnittoption(a, schnitt) >= 0
        && std::any_of(a.optionen.begin(), a.optionen.end(),
                       [&](const Schnittoption &o) { return o.paare == schnitt && o.zulaessigkeit != Zulaessigkeit::Unzulaessig; }))
        return std::nullopt;
    std::vector<std::string> erlaubt;
    for (const auto &opt : a.optionen)
        if (const std::string n = std::to_string(opt.paare); opt.zulaessigkeit != Zulaessigkeit::Unzulaessig
                                                            && std::find(erlaubt.begin(), erlaubt.end(), n) == erlaubt.end())
            erlaubt.push_back(n);
    return blockiert(erlaubt.empty() ? satz("Diese Paarzahl ist nach dem Regelwerk nicht zulässig.")
                                     : satz("Diese Paarzahl ist nach dem Regelwerk nicht zulässig. Zulässig: %1.", verbinde(erlaubt, ", ")));
}

std::optional<Hindernis> schnittHindernis(const Turnier &t, const Runde &r, int ri, const Regelwerk &regeln)
{
    const Schnittanalyse a = schnittanalyse(t, ri, regeln);
    const Kreuzauswertung ka = werteKreuzrunde(t, ri, regeln);
    const auto &mog = a.basis.moeglicheSchnitte.empty() || !nachMehrheit(t, ri, regeln) ? ka.ergebnis.moeglicheSchnitte
                                                                                         : a.basis.moeglicheSchnitte;
    if (std::find(mog.begin(), mog.end(), r.schnitt) == mog.end())
        return schnittUnmoeglich(a, r.schnitt);
    if (auto x = schnittUnzulaessig(a, r.schnitt))
        return x;
    // Regel-Engine Schritt 5: der Ablauf muss nach dieser Runde eine Phase vorsehen.
    Schrittanfrage anfrage;
    anfrage.runde = ri;
    anfrage.paare = r.schnitt;
    if (const Engineschritt s = naechsterSchritt(t, regeln, anfrage); s.art == Schrittart::Fehler)
        return blockiert(s.fehler);
    if (schnittBrauchtBegruendung(a, r.schnitt) && r.schnittBegruendung.empty())
        return wartet(satz("Die Entscheidung braucht eine Begründung für den Turnierbericht."));
    return std::nullopt;
}

Hindernis hindernisQualifikation(const Veranstaltung &v, const Turnier &t, const Runde *r, int ri)
{
    if (!r || !istKreuzrunde(*r))
        return blockiert(satz("Keine Kreuzrunde."));
    Hindernis h;
    if (folgtHoffnungsrunde(t, ri)) { // die Entscheidung steht in der Hoffnungsrunde
        h.stand = satz("%1 direkt weiter, %2 in der Hoffnungsrunde", direktQualifizierte(t, ri + 1).size(),
                       t.runden[static_cast<size_t>(ri) + 1].startnummern.size());
        return h;
    }
    if (r->schnitt < mindestschnitt(t, *r))
        return wartet(r->direktWeiter.empty() ? satz("Die Paarzahl der nächsten Runde ist nicht gewählt.")
                                              : satz("Die Zahl der Aufsteiger ist nicht gewählt."));
    if (const auto x = schnittHindernis(t, *r, ri, regelnDesTurniers(v, t)))
        return *x;
    h.stand = r->direktWeiter.empty() ? satz("%1 Paare kommen weiter", r->schnitt)
                                      : satz("%1 Aufsteiger, dazu %2 direkt Qualifizierte", r->schnitt, direktQualifizierte(t, ri).size());
    return h;
}

// Eine angesetzte Stichrunde ist überholt oder nicht gewertet; `grund` gilt für den Gleichstand um Platz 1.
std::optional<Hindernis> stichrundeOffen(const Turnier &t, const Stichrunde &s, const std::string &grund, const Regelwerk &regeln)
{
    const bool ueberholt = stichrundeUeberholt(t, s);
    if (s.zweck == Stichrundenzweck::Meisterschaft && !ueberholt) // F I 6.5.6: Wer berechtigt ist, muss zum Ergebnis passen
        return std::nullopt;
    if (!ueberholt) {
        if (werteStichrundeImTurnier(t, s, regeln).auswertbar)
            return std::nullopt;
        return wartet(satz("Die Stichrunde ist noch nicht gewertet."));
    }
    if (s.zweck == Stichrundenzweck::Meisterschaft || s.zweck == Stichrundenzweck::Relegation)
        return wartet(stichrundeUnvollstaendig(t, s, regeln));
    if (!stichrundeUmPlatzEinsOffen(t))
        return std::nullopt;
    return wartet(s.zweck == Stichrundenzweck::Qualifikation ? stichrundeUnvollstaendig(t, s, regeln) : grund);
}

std::optional<Hindernis> stichrundenHindernis(const Turnier &t, const Regelwerk &regeln)
{
    // Über einen Gleichstand, den eine Stichrunde lösen kann, entscheidet jemand, bevor es weitergeht.
    const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln);
    if (a.siegerDisqualifiziert)
        return wartet(satz("Der Sieger ist disqualifiziert: Redance um Platz 1 noch nicht angesetzt."));
    if (a.moeglich && !bleibtGeteilt(t, a))
        return wartet(satz("Platz %1 ist geteilt: Stichrunde noch nicht entschieden.", a.platz.von));
    for (const Stichrunde &s : t.stichrunden)
        if (auto x = stichrundeOffen(t, s, a.grund, regeln))
            return x;
    const Stichrundenanlass m = stichrundeZurMeisterschaft(t, regeln);
    if (m.moeglich && m.zweck == Stichrundenzweck::Relegation) // TSO I 21.3, 24.5, 25.5
        return wartet(satz("Die Relegation ist nicht eindeutig: Platzierungsrunde noch nicht angesetzt."));
    if (m.moeglich && m.zweck == Stichrundenzweck::Qualifikation) // TSO I 21.3
        return wartet(satz("Die Qualifikation ist nicht eindeutig: Platzierungsrunde um Platz %1 noch nicht angesetzt.", platzText(m.platz)));
    return std::nullopt;
}

Hindernis hindernisEndrundenergebnis(const Veranstaltung &v, const Turnier &t, const Runde *r)
{
    if (!r || istKreuzrunde(*r))
        return blockiert(satz("Keine Endrunde."));
    if (!werteEndrundeImTurnier(t, *r).auswertbar)
        return blockiert(satz("Die Endrunde ist nicht auswertbar."));
    if (const auto x = stichrundenHindernis(t, regelnDesTurniers(v, t)))
        return *x;
    Hindernis h;
    h.stand = satz("Das Ergebnis liegt vor");
    return h;
}

Hindernis hindernisTurnierende(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return blockiert(satz("Das Turnier ist abgeschlossen."));
    // B19: Fehlende Unterlagen sind normale Restarbeit (Wartet); nur Fehler wie
    // im Wertungsgericht oder bei den Eingaben sperren (Blockiert).
    const auto offen = offeneAbschlusspunkte(abschlusslageImTurnier(v, t, k.abschluss));
    Hindernis h;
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
                : satz("%1, davon %2 Fehler (nicht mehr korrigierbar).", h.stand, fehler), h);
    return wartet(h.stand, h);
}

} // namespace

Hindernis weiterHindernis(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen)
        return blockiert(satz("Das Turnier fällt aus."));
    // Kombiniertes Turnier (TSO F I 6.1): getanzt wird nur im führenden Turnier.
    if (const Turnier *f = fuehrendesTurnier(v, t))
        return blockiert(
            satz("Mit „%1“ kombiniert: gemeinsam getanzt wird dort, die Plätze kommen aus dem Teilergebnis.", f->titel));
    const int ri = t.ablauf.runde;
    const Runde *r = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<size_t>(ri)] : nullptr;
    switch (t.ablauf.schritt) {
    case Ablaufschritt::Pruefung: return hindernisPruefung(v, t, k);
    case Ablaufschritt::Checkin: return hindernisCheckin(v, t, k);
    case Ablaufschritt::Rundenermittlung: return hindernisRundenermittlung(v, t, r, ri);
    case Ablaufschritt::Wertung: return hindernisWertung(v, t, r, ri);
    case Ablaufschritt::Qualifikation: return hindernisQualifikation(v, t, r, ri);
    case Ablaufschritt::Endrundenergebnis: return hindernisEndrundenergebnis(v, t, r);
    case Ablaufschritt::Turnierende: return hindernisTurnierende(v, t, k);
    }
    return {};
}

std::string weiterGesperrt(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k)
{
    return weiterHindernis(v, t, k).text;
}

} // namespace tz

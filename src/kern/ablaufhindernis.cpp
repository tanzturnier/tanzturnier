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

} // namespace tz

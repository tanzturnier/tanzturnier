#include "kern/gerichtswechsel.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

bool hatGewertet(const Turnier &t, const Runde &r, int wrId)
{
    const auto &ids = effektiveWertungsrichter(t, r);
    if (istAjsRunde(r)) {
        for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
            if (ajsZettelstand(t, r, wrId, d).ist > 0)
                return true;
        return false;
    }
    if (r.eingabeart == Eingabeart::Kreuzsumme && erfassungsart(r) == Erfassungsart::Kreuze)
        return r.maske == Eingabemaske::Summenzettel
                   ? std::any_of(r.zettelsummen.begin(), r.zettelsummen.end(), [wrId](const Zettelsumme &z) { return z.wertungsrichterId == wrId; })
                   : std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int n) { return n >= 0; }); // seine Kreuze stecken in jeder Summe
    const auto w = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), wrId) - ids.begin());
    if (w == ids.size())
        return false;
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            if (w < zeile.size() && zeile[w] != 0)
                return true;
    return std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), wrId) != r.erfassteZettel.end()
           || std::any_of(r.lifts.begin(), r.lifts.end(), [wrId](const Liftwertung &l) { return l.wertungsrichterId == wrId; });
}

bool gerichtswechselAbLaufenderRunde(const Turnier &t)
{
    return gerichtswechselAbRunde(t) <= std::max(0, t.ablauf.runde);
}

std::string richterImVermerk(const Veranstaltung &v, int wrId)
{
    const Wertungsrichter *w = findeWertungsrichter(v, wrId);
    return w ? w->kennung + " " + w->name : std::to_string(wrId);
}

std::string streicheInLaufenderRunde(Turnier &t, int wrId)
{
    if (t.ablauf.runde < 0 || t.ablauf.runde >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(t.ablauf.runde)];
    const bool summen = r.eingabeart == Eingabeart::Kreuzsumme && r.maske != Eingabemaske::Summenzettel && erfassungsart(r) == Erfassungsart::Kreuze;
    if (!r.beendet.empty() || !streicheAusLaufenderRunde(t, t.ablauf.runde, wrId))
        return {};
    unterlagenVeraltet(t);
    const int rest = static_cast<int>(effektiveWertungsrichter(t, r).size()) - static_cast<int>(istAjsRunde(r) ? r.ajs.ausgefallen.size() : 0);
    std::string text = satz(". Seine Wertungen in dieser Runde (%1) sind gestrichen; sie wird mit den verbliebenen %2 Wertungsrichtern zu Ende "
                            "gewertet (Entscheidung der Turnierleitung).", rundenName(t, t.ablauf.runde), rest);
    if (summen)
        text += satz(" Die Kreuzsummen dieser Runde wurden geleert und ohne seinen Zettel neu eingegeben.");
    return text;
}

std::string stichrundenvermerk(const Turnier &t, int wrId)
{
    const int i = stichrundeOhneWertungsrichter(t, wrId);
    return i < 0 ? std::string()
                 : satz(" Seine Wertungen in der laufenden Stichrunde sind gestrichen; sie wird mit den verbliebenen %1 Wertungsrichtern zu Ende gewertet.",
                        richterDerStichrunde(t, t.stichrunden[static_cast<std::size_t>(i)]).size() - 1);
}

std::string ersatzvermerk(const Veranstaltung &v, const Turnier &t, const Ersatzvermerk &e)
{
    const Regelwerk &fassung = regelnDesTurniers(v, t);
    const std::string neu = richterImVermerk(v, e.neuId), alt = richterImVermerk(v, e.altId);
    std::string text = e.begonnen && e.abDieserRunde
                           ? satz("Ersatzwertungsrichter %1 für %2 ab dieser Runde (%3)", neu, alt, rundenName(t, t.ablauf.runde))
                       : e.begonnen ? satz("Ersatzwertungsrichter %1 für %2 ab der nächsten Runde", neu, alt)
                                    : satz("Ersatzwertungsrichter %1 für %2 ab Turnierbeginn", neu, alt);
    if (e.regel == Ersatzregel::NurDurchChairperson)
        text = regelGilt(fassung, Fundstelle::ErsatzDurchChairperson)
                   ? satz("Entscheidung der Chairperson %1 (%2): %3", e.chairperson, tsoFundstelle(fassung, Fundstelle::ErsatzDurchChairperson), text)
                   : satz("Entscheidung der Chairperson %1: %2", e.chairperson, text);
    else if (e.regel == Ersatzregel::OhneChairperson)
        text = regelGilt(fassung, Fundstelle::ErsatzDurchChairperson)
                   ? satz("Einsatz nach Turnierbeginn (%1), keine Chairperson benannt (%2). Ersatz entschieden von %3: %4",
                          tsoFundstelle(fassung, Fundstelle::KeinAustauschWertungsrichter), fundstelle(fassung, Fundstelle::ErsatzDurchChairperson),
                          e.entschiedenVon, text)
                   : satz("Keine Chairperson benannt. Ersatz entschieden von %1: %2", e.entschiedenVon, text);
    else if (regelGilt(fassung, Fundstelle::ErsatzBeiTurnierbeginn))
        text += " (" + tsoFundstelle(fassung, Fundstelle::ErsatzBeiTurnierbeginn) + ")";
    if (!e.begruendung.empty())
        text += satz(". Begründung: %1", e.begruendung);
    if (!e.verstoesse.empty())
        text += satz(". Trotz Regelverstoß eingesetzt – %1", e.verstoesse);
    return text;
}

std::string ausfallvermerk(const Veranstaltung &v, const Turnier &t, int wrId, const std::string &begruendung)
{
    const std::string text = satz("Wertungsrichter %1 fällt aus (%2)", richterImVermerk(v, wrId), rundenName(t, t.ablauf.runde));
    return begruendung.empty() ? text : text + ": " + begruendung;
}

// Ohne Fundstelle (WDSF, Breitensport) gibt es keine Vorschrift dazu.
static std::string weiterMitDenUebrigen(int rest, bool abDieserRunde, const std::string &fundstelle)
{
    if (fundstelle.empty())
        return abDieserRunde ? satz(". Ab dieser Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", rest)
                             : satz(". Ab der nächsten Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", rest);
    return abDieserRunde ? satz(". Ab dieser Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet "
                                "(kein Austausch während des Turniers, %2).", rest, fundstelle)
                         : satz(". Ab der nächsten Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet "
                                "(kein Austausch während des Turniers, %2).", rest, fundstelle);
}

std::optional<std::string> nimmOhneErsatzHeraus(const Veranstaltung &v, Turnier &t, int wrId, bool auchLaufendeRunde, bool beiWdsfGemeldet)
{
    const bool abDieser = gerichtswechselAbLaufenderRunde(t);
    const std::string stichrunde = stichrundenvermerk(t, wrId);
    if (!nimmWertungsrichterHeraus(t, wrId)) // gewertete Runden behalten ihres
        return std::nullopt;
    const int rest = aktiveWertungsrichter(t);
    const std::string fs = istBreitensportwettbewerb(t) ? std::string() : tsoFundstelle(regelnDesTurniers(v, t), Fundstelle::KeinAustauschWertungsrichter);
    std::string text = auchLaufendeRunde && !abDieser ? streicheInLaufenderRunde(t, wrId) : std::string();
    if (text.empty())
        text = weiterMitDenUebrigen(rest, abDieser, fs);
    text += stichrunde;
    if (beiWdsfGemeldet)
        text += satz(" Ohne Ersatz bleibt er bei der WDSF gemeldet, ohne Wertung.");
    return text;
}

} // namespace tz

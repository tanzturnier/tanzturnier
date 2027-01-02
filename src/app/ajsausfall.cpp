#include "ajsausfall.h"

#include "kern/ajs.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

std::optional<std::string> trageAjsAusfallEin(const Turnier &t, Runde &r, int nr, int abTanz, Ausfallart art, const std::string &begruendung)
{
    if (!istAjsRunde(r) || std::find(r.startnummern.begin(), r.startnummern.end(), nr) == r.startnummern.end())
        return std::nullopt;
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    if (abTanz < 0 || abTanz >= std::max(1, taenze))
        return std::nullopt;
    if (art == Ausfallart::Disqualifikation && begruendung.empty())
        return std::nullopt;
    auto &l = r.ausfaelle;
    const auto &tn = effektiveTaenze(t, r);
    const auto text = [&](const Rundenausfall &x) {
        const std::string art = x.art == Ausfallart::Disqualifikation ? satz("Disqualifikation") : satz("Rückzug");
        return (x.abTanz > 0 && x.abTanz < taenze ? satz("%1 ab %2", art, tn[static_cast<std::size_t>(x.abTanz)]) : art)
               + (x.begruendung.empty() ? "" : " (" + x.begruendung + ")");
    };
    const Rundenausfall neu{nr, abTanz, art, false, begruendung};
    if (const auto alt = std::find_if(l.begin(), l.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; }); alt != l.end()) {
        if (alt->art == Ausfallart::Disqualifikation && begruendung.empty())
            return std::nullopt; // eine Entscheidung verschwindet nicht ohne Begründung (C 19.2)
        const std::string vorher = text(*alt);
        l.erase(alt);
        l.push_back(neu);
        return satz("AJS, Nr. %1: Vermerk „%2“ ersetzt durch „%3“", nr, vorher, text(neu));
    }
    l.push_back(neu);
    return art == Ausfallart::Disqualifikation ? satz("AJS: Paar %1 disqualifiziert (%2)", nr, begruendung)
           : abTanz == 0                       ? satz("AJS: Paar %1 zieht vor der Runde zurück", nr)
                                               : satz("AJS: Paar %1 zieht ab %2 zurück", nr, tn[static_cast<std::size_t>(abTanz)]);
}

std::optional<std::string> nimmAjsAusfallZurueck(Runde &r, int nr, const std::string &begruendung)
{
    auto &l = r.ausfaelle;
    const auto alt = std::find_if(l.begin(), l.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
    if (alt == l.end())
        return std::nullopt;
    const bool dq = alt->art == Ausfallart::Disqualifikation;
    if (dq && begruendung.empty())
        return std::nullopt; // wie beim Eintragen: Entscheidung mit Begründung (C 19.2)
    const std::string grund = alt->begruendung.empty() ? "–" : alt->begruendung;
    l.erase(alt);
    return dq ? satz("AJS: Disqualifikation von Paar %1 (%2) zurückgenommen. Begründung: %3", nr, grund, begruendung)
              : satz("AJS: Rückzug von Paar %1 zurückgenommen", nr);
}

} // namespace tz

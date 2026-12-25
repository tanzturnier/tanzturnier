#include "kern/fundstellen.h"
#include "kern/satz.h"

namespace tz {

namespace {

struct Eintrag {
    Fundstelle f;
    const char *schluessel;
};

const Eintrag kSchluessel[] = {
    {Fundstelle::QualifizierteBekanntgeben, "qualifizierteBekanntgeben"},
    {Fundstelle::ErgebnisAusgeschiedene, "ergebnisAusgeschiedene"},
    {Fundstelle::GeschlageneTeilnehmende, "geschlageneTeilnehmende"},
    {Fundstelle::Turnierbericht, "turnierbericht"},
    {Fundstelle::WertungszettelEinsenden, "wertungszettelEinsenden"},
    {Fundstelle::Disqualifikation, "disqualifikation"},
    {Fundstelle::DisqualifikationBegruendung, "disqualifikationBegruendung"},
    {Fundstelle::StichrundePflicht, "stichrundePflicht"},
    {Fundstelle::StichrundeAlleTaenze, "stichrundeAlleTaenze"},
    {Fundstelle::StichrundeGeteilt, "stichrundeGeteilt"},
    {Fundstelle::GeneralLookPause, "generalLookPause"},
    {Fundstelle::PauseZwischenRunden, "pauseZwischenRunden"},
    {Fundstelle::GleichstandPlatzEins, "gleichstandPlatzEins"},
    {Fundstelle::VerwarnungSchrittbegrenzung, "verwarnungSchrittbegrenzung"},
    {Fundstelle::DisqualifikationSchritt, "disqualifikationSchritt"},
    {Fundstelle::ZweiteVerwarnungSchritt, "zweiteVerwarnungSchritt"},
    {Fundstelle::ErsatzBeiTurnierbeginn, "ersatzBeiTurnierbeginn"},
    {Fundstelle::ErsatzDurchChairperson, "ersatzDurchChairperson"},
    {Fundstelle::ChairpersonVermerk, "chairpersonVermerk"},
    {Fundstelle::KeinAustauschWertungsrichter, "keinAustauschWertungsrichter"},
    {Fundstelle::GenehmigungWrZahl, "genehmigungWrZahl"},
    {Fundstelle::WertungsrichterZahl, "wertungsrichterZahl"},
    {Fundstelle::AufstiegDurchBeschluss, "aufstiegDurchBeschluss"},
    {Fundstelle::AufstiegDurchBeschlussSolo, "aufstiegDurchBeschlussSolo"},
    {Fundstelle::BeschlussErsatzbestaetigung, "beschlussErsatzbestaetigung"},
    {Fundstelle::BeschlussErsatzbestaetigungSolo, "beschlussErsatzbestaetigungSolo"},
};

} // namespace

const char *fundstellenSchluessel(Fundstelle f)
{
    for (const Eintrag &e : kSchluessel)
        if (e.f == f)
            return e.schluessel;
    return "";
}

bool fundstellePflicht(Fundstelle f)
{
    return f != Fundstelle::AufstiegDurchBeschluss && f != Fundstelle::AufstiegDurchBeschlussSolo
           && f != Fundstelle::BeschlussErsatzbestaetigung && f != Fundstelle::BeschlussErsatzbestaetigungSolo;
}

const std::vector<Fundstelle> &alleFundstellen()
{
    static const std::vector<Fundstelle> l = [] {
        std::vector<Fundstelle> v;
        for (const Eintrag &e : kSchluessel)
            v.push_back(e.f);
        return v;
    }();
    return l;
}

std::string fundstelle(const Regelwerk &r, Fundstelle f)
{
    const std::string k = fundstellenSchluessel(f);
    for (const auto &e : r.regeln.fundstellen)
        if (e.first == k)
            return e.second;
    return {};
}

std::string fundstelle(const Regelwerk *r, Fundstelle f)
{
    return r ? fundstelle(*r, f) : std::string();
}

std::string tsoFundstelle(const Regelwerk &r, Fundstelle f)
{
    const std::string s = fundstelle(r, f);
    if (s.empty() || r.regeln.fundstellenPraefix.empty())
        return s;
    return r.regeln.fundstellenPraefix + " " + s;
}

bool regelGilt(const Regelwerk &r, Fundstelle f)
{
    return !fundstelle(r, f).empty();
}

std::string geschlagenHinweis(const Regelwerk &r)
{
    const std::string f = r.regeln.schalter.geschlageneAusweisen
                              ? tsoFundstelle(r, Fundstelle::GeschlageneTeilnehmende)
                              : std::string();
    return satz("Geschl. = Zahl der geschlagenen Teilnehmenden (%1); disqualifizierte Paare zählen nicht mit.",
                (!f.empty() ? f : r.verband == "WDSF" ? satz("Angabe des Programms") : satz("Angabe des Programms, nach dieser TSO-Fassung keine Pflicht")));
}

} // namespace tz

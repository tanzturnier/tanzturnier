#include "begriffe.h"

#include <cctype>
#include <map>

namespace tz {

namespace {

const std::map<std::string, std::string> &tabelle()
{
    static const std::map<std::string, std::string> t = {
        // Tänze
        {"Langsamer Walzer", "Waltz"},
        {"Tango", "Tango"},
        {"Wiener Walzer", "Viennese Waltz"},
        {"Slowfox", "Slow Foxtrot"},
        {"Quickstep", "Quickstep"},
        {"Samba", "Samba"},
        {"Cha-Cha-Cha", "Cha Cha Cha"},
        {"Cha Cha Cha", "Cha Cha Cha"},
        {"Rumba", "Rumba"},
        {"Paso Doble", "Paso Doble"},
        {"Jive", "Jive"},
        // Turnierarten
        {"Standard", "Standard"},
        {"Latein", "Latin"},
        {"Kombination", "Ten Dance"},
        {"Zehn Tänze", "Ten Dance"},
        {"Vortrag", "Performance"},
        {"Standard (5 Paare)", "Standard (5 couples)"},
        {"Standard (6 Paare)", "Standard (6 couples)"},
        {"Standard (7 Paare)", "Standard (7 couples)"},
        {"Standard (8 Paare)", "Standard (8 couples)"},
        {"Latein (5 Paare)", "Latin (5 couples)"},
        {"Latein (6 Paare)", "Latin (6 couples)"},
        {"Latein (7 Paare)", "Latin (7 couples)"},
        {"Latein (8 Paare)", "Latin (8 couples)"},
        // Startgruppen (Abkürzungen und ausgeschrieben)
        {"Hgr.", "Adult"},
        {"Hauptgruppe", "Adult"},
        {"Kin.", "Juvenile"},
        {"Kinder", "Juvenile"},
        {"Jun.", "Junior"},
        {"Junioren", "Junior"},
        {"Jug.", "Youth"},
        {"Jugend", "Youth"},
        {"Sen.", "Senior"},
        {"Senioren", "Senior"},
        {"Mas.", "Masters"},
        // Rundennamen
        {"Vorrunde", "First round"},
        {"Endrunde", "Final"},
        {"Finale", "Final"},
        {"Zwischenrunde", "Intermediate round"},
        {"Sichtung", "Viewing round"},
        {"Platzierungsrunde", "Placing round"},
        {"Großes Finale", "A final"},
        {"Kleines Finale", "B final"},
        {"Hoffnungsrunde", "Re-dance"},
        {"Stichrunde", "Dance-off"},
        {"Halbfinale", "Semi-final"},
        {"Viertelfinale", "Quarter-final"},
        {"Battle um Platz 1", "Battle for place 1"}, // TAF E.1.7.4, Namen aus der Regeldatei
        {"Battle um Platz 3", "Battle for place 3"},
        // Rollen
        {"Wertungsrichter", "Adjudicator"},
        {"Turnierleiter", "Tournament Director"},
        {"Supervisor", "Supervisor"},
        {"Turnierleitung", "Officials"},
        {"Beisitzer", "Assessor"},
        {"Chairperson", "Chairperson"},
        {"Protokoll", "Scrutineer"},
        {"Musik/DJ", "Music/DJ"},
        {"Protokollführer", "Scrutineer"},
        {"Auswerter", "Scrutineer"},
        {"Kontrollkommission", "Invigilator"},
        {"Moderator", "MC"},
        {"Moderatorin", "MC"},
        {"Moderation", "MC"},
    };
    return t;
}

} // namespace

std::string englischerBegriff(const std::string &deutsch)
{
    if (const auto paar = deutsch.find(", Paar "); paar != std::string::npos) { // Team Match: „Samba, Paar 3“
        const std::string tanz = englischerBegriff(deutsch.substr(0, paar));
        return tanz.empty() ? std::string() : tanz + ", Couple " + deutsch.substr(paar + 7);
    }
    const auto it = tabelle().find(deutsch);
    return it == tabelle().end() ? std::string() : it->second;
}

std::string tanzkuerzel(const std::string &tanz)
{
    static const std::pair<const char *, const char *> kuerzel[] = {
        {"Langsamer Walzer", "LW"}, {"Tango", "TG"},       {"Wiener Walzer", "WW"},
        {"Slowfox", "SF"},          {"Quickstep", "QS"},   {"Samba", "SB"},
        {"Cha-Cha-Cha", "CC"},      {"Cha Cha Cha", "CC"}, {"Rumba", "RB"},
        {"Paso Doble", "PD"},       {"Jive", "JV"},
    };
    for (const auto &[name, kurz] : kuerzel)
        if (tanz == name)
            return kurz;
    return {};
}

std::string englischesTanzkuerzel(const std::string &tanz)
{
    static const std::map<std::string, std::string> k = {
        {"Langsamer Walzer", "W"}, {"Tango", "T"},  {"Wiener Walzer", "V"}, {"Slowfox", "F"},
        {"Quickstep", "Q"},        {"Samba", "S"},  {"Cha-Cha-Cha", "C"},   {"Cha Cha Cha", "C"},
        {"Rumba", "R"},            {"Paso Doble", "P"}, {"Jive", "J"},
    };
    const auto it = k.find(tanz);
    return it == k.end() ? std::string() : it->second;
}

std::string englischeBezeichnung(const std::string &deutsch)
{
    // Nur Startgruppen und Turnierarten, damit frei erfasste Titel sonst
    // unverändert bleiben ("… der Jugend" wird nicht zu "… der Youth").
    static const std::map<std::string, std::string> woerter = {
        {"Hgr.", "Adult"},     {"Hauptgruppe", "Adult"}, {"Kin.", "Juvenile"}, {"Kinder", "Juvenile"},
        {"Jun.", "Junior"},    {"Junioren", "Junior"},   {"Jug.", "Youth"},    {"Sen.", "Senior"},
        {"Senioren", "Senior"}, {"Mas.", "Masters"},     {"Latein", "Latin"},  {"Standard", "Standard"},
        {"Kombination", "Ten Dance"},
    };
    std::string ergebnis, wort;
    auto anhaengen = [&] {
        if (wort.empty())
            return;
        const auto it = woerter.find(wort);
        ergebnis += it == woerter.end() ? wort : it->second;
        wort.clear();
    };
    for (char c : deutsch) {
        if (c == ' ') {
            anhaengen();
            ergebnis += c;
        } else {
            wort += c;
        }
    }
    anhaengen();
    // „Unter 8“ (TSO F III 70.1) nur als Startgruppe: am Anfang, auch hinter „Solo“ oder „Synchro Duo“.
    for (const std::string vor : {"", "Solo ", "Synchro Duo "})
        if (ergebnis.starts_with(vor + "Unter 8") && (ergebnis.size() == vor.size() + 7 || ergebnis[vor.size() + 7] == ' '))
            ergebnis.replace(vor.size(), 5, "Under");
    return ergebnis;
}

std::string englischerRundenname(const std::string &deutsch, bool vorEndrunde)
{
    // Zahl vor `endung` („2. Zwischenrunde“, „1. Runde“), sonst leer.
    auto nummer = [&](const std::string &endung) {
        if (deutsch.size() <= endung.size() || deutsch.compare(deutsch.size() - endung.size(), endung.size(), endung) != 0)
            return std::string();
        const std::string nr = deutsch.substr(0, deutsch.size() - endung.size());
        for (char c : nr)
            if (!std::isdigit(static_cast<unsigned char>(c)))
                return std::string();
        return nr;
    };
    if (const std::string nr = nummer(". Zwischenrunde"); !nr.empty())
        return vorEndrunde ? std::string("Semi-final") : "Intermediate round " + nr;
    if (const std::string nr = nummer(". Runde"); !nr.empty())
        return "Round " + nr;
    const std::string e = englischerBegriff(deutsch);
    return e.empty() ? deutsch : e;
}

} // namespace tz

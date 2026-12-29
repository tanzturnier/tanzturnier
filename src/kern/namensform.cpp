#include "kern/namensform.h"

#include <cstddef>

namespace tz {

namespace {

// Länge des UTF-8-Zeichens ab `i` samt angehängter Akzente (U+0300 bis U+036F),
// damit auch ein zerlegtes „Ö“ ganz bleibt.
std::size_t zeichenlaenge(const std::string &t, std::size_t i)
{
    const auto byte = [&t](std::size_t k) { return k < t.size() ? static_cast<unsigned char>(t[k]) : 0U; };
    std::size_t n = i + 1;
    while ((byte(n) & 0xC0U) == 0x80U)
        ++n;
    while (byte(n) == 0xCCU || (byte(n) == 0xCDU && byte(n + 1) < 0xB0U))
        n += 2;
    return (n < t.size() ? n : t.size()) - i;
}

bool leerzeichen(const std::string &zeichen)
{
    return zeichen == " " || zeichen == "\t" || zeichen == "\n" || zeichen == "\r" || zeichen == "\u00a0";
}

void entferne(std::string &t, const std::string &teil)
{
    for (std::size_t i = t.find(teil); i != std::string::npos; i = t.find(teil, i))
        t.erase(i, teil.size());
}

std::string kurzform(const Person &p, bool mitInitialen)
{
    if (p.nachname.empty() || p.vorname.empty())
        return p.nachname.empty() ? p.vorname : p.nachname;
    return mitInitialen ? initialen(p.vorname) + ' ' + p.nachname : p.nachname;
}

} // namespace

std::string initialen(const std::string &vorname)
{
    std::string aus;
    bool anfang = true, luecke = false;
    for (std::size_t i = 0; i < vorname.size();) {
        const std::string z = vorname.substr(i, zeichenlaenge(vorname, i));
        i += z.size();
        if (leerzeichen(z)) {
            luecke = !aus.empty();
            anfang = true;
            continue;
        }
        if (luecke)
            aus += ' ';
        luecke = false;
        if (z == "-") {
            aus += z;
            anfang = true;
        } else if (anfang) {
            aus += z + '.';
            anfang = false;
        }
    }
    return aus;
}

std::vector<std::string> kurznamen(const Starter &s)
{
    if (s.art == StarterArt::Team && !s.teamname.empty()) {
        std::string kurz = s.teamname;
        entferne(kurz, " e. V.");
        entferne(kurz, " e.V.");
        return kurz == s.teamname ? std::vector<std::string>() : std::vector<std::string>{kurz};
    }
    std::vector<std::string> aus;
    for (const bool mitInitialen : {true, false}) {
        std::string t = kurzform(s.partner, mitInitialen);
        if (s.art != StarterArt::Einzel)
            if (const std::string b = kurzform(s.partnerin, mitInitialen); !b.empty())
                t += t.empty() ? b : " / " + b;
        aus.push_back(t);
    }
    return aus;
}

} // namespace tz

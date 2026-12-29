#include "kern/namensform.h"

#include "kern/stammdaten.h"

#include <algorithm>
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

constexpr std::size_t kNachnameHoechstens = 10; // Zeichen mit Punkt

std::vector<std::string> zeichen(const std::string &t)
{
    std::vector<std::string> aus;
    for (std::size_t i = 0; i < t.size(); i += aus.back().size())
        aus.push_back(t.substr(i, zeichenlaenge(t, i)));
    return aus;
}

bool trennt(const std::string &z) { return z == "-" || leerzeichen(z); }

// Zeichen vor dem ersten tragenden Teil: Zusätze wie „von der“ und Teile bis drei
// Buchstaben („De“, „Al“) sagen allein nichts und bleiben mit dem nächsten zusammen.
std::size_t zusatzlaenge(const std::vector<std::string> &z)
{
    for (std::size_t anfang = 0; anfang < z.size();) {
        std::size_t ende = anfang;
        while (ende < z.size() && !trennt(z[ende]))
            ++ende;
        const bool klein = ende > anfang && z[anfang].size() == 1 && z[anfang][0] >= 'a' && z[anfang][0] <= 'z';
        if (!klein && ende - anfang > 3)
            return anfang;
        anfang = ende + 1;
    }
    return z.size(); // nichts Tragendes: ganz lassen
}

// "von der Probst-Musterfeld" → "von der Probst-M."
std::string doppelnameKurz(const std::string &nachname)
{
    const std::vector<std::string> z = zeichen(nachname);
    std::string aus;
    bool erster = true;
    std::size_t i = zusatzlaenge(z);
    for (std::size_t k = 0; k < i; ++k)
        aus += z[k];
    while (i < z.size()) {
        std::size_t ende = i;
        while (ende < z.size() && !trennt(z[ende]))
            ++ende;
        const bool ganz = erster || ende - i <= 3;
        for (std::size_t k = i; k < (ganz ? ende : i + 1); ++k)
            aus += z[k];
        if (!ganz)
            aus += '.';
        if (ende < z.size())
            aus += z[ende];
        erster = false;
        i = ende + 1;
    }
    return aus;
}

// Auf 10 Zeichen; vom tragenden Teil bleibt mindestens der erste Buchstabe.
std::string nachnameGekappt(const std::string &nachname)
{
    std::vector<std::string> z = zeichen(nachname);
    const std::size_t zusatz = zusatzlaenge(z), bis = std::max(kNachnameHoechstens - 1, zusatz + 1);
    if (z.size() <= kNachnameHoechstens || zusatz == z.size() || bis + 1 >= z.size())
        return nachname;
    z.erase(z.begin() + static_cast<std::ptrdiff_t>(bis), z.end());
    while (z.size() > 1 && (trennt(z.back()) || z.back() == "."))
        z.pop_back();
    std::string aus;
    for (const std::string &x : z)
        aus += x;
    return aus + '.';
}

enum class Stufe { Initialen, Nachnamen, DoppelnamenKurz, Gekappt };

std::string kurzform(const Person &p, Stufe stufe, bool mitInitialen)
{
    if (p.nachname.empty())
        return p.vorname;
    std::string nach = p.nachname;
    if (stufe == Stufe::DoppelnamenKurz || stufe == Stufe::Gekappt)
        nach = doppelnameKurz(nach);
    if (stufe == Stufe::Gekappt)
        nach = nachnameGekappt(nach);
    return mitInitialen && !p.vorname.empty() ? initialen(p.vorname) + ' ' + nach : nach;
}

std::string kurzform(const Starter &s, Stufe stufe)
{
    const bool initialen = stufe == Stufe::Initialen;
    std::string a = kurzform(s.partner, stufe, initialen);
    if (s.art == StarterArt::Einzel)
        return a;
    std::string b = kurzform(s.partnerin, stufe, initialen);
    if (!initialen && a == b) { // „Muster / Muster“ sagt nicht, wer wer ist
        a = kurzform(s.partner, stufe, true);
        b = kurzform(s.partnerin, stufe, true);
    }
    return a.empty() || b.empty() ? a + b : a + " / " + b;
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
    const std::string voll = anzeigename(s);
    if (!s.kurzname.empty())
        return s.kurzname == voll ? std::vector<std::string>() : std::vector<std::string>{s.kurzname};
    std::vector<std::string> aus;
    std::size_t laenge = zeichen(voll).size();
    const auto dazu = [&](const std::string &t) {
        if (const std::size_t n = zeichen(t).size(); n < laenge) {
            aus.push_back(t);
            laenge = n;
        }
    };
    if (s.art == StarterArt::Team && !s.teamname.empty()) {
        std::string kurz = s.teamname;
        entferne(kurz, " e. V.");
        entferne(kurz, " e.V.");
        dazu(kurz);
        return aus;
    }
    for (const Stufe stufe : {Stufe::Initialen, Stufe::Nachnamen, Stufe::DoppelnamenKurz, Stufe::Gekappt})
        dazu(kurzform(s, stufe));
    return aus;
}

std::string schmalerName(const Starter &s)
{
    if (!s.kurzname.empty())
        return s.kurzname;
    if (s.art == StarterArt::Team || s.partner.nachname.empty() || (s.art != StarterArt::Einzel && s.partnerin.nachname.empty()))
        return anzeigename(s);
    return kurzform(s, Stufe::Nachnamen);
}

} // namespace tz

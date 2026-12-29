// Gemeinsame Rechenhilfen der Abweichungsberichte (nur innerhalb von src/kern).
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace tz::abweichung {

inline long long rundeHalbWeg(long long zaehler, long long nenner)
{
    const long long z = std::llabs(zaehler);
    const long long q = (2 * z + nenner) / (2 * nenner);
    return zaehler < 0 ? -q : q;
}

// Doppelter Median, damit er ganzzahlig bleibt.
template <typename T> T median2(std::vector<T> l)
{
    std::sort(l.begin(), l.end());
    const std::size_t n = l.size();
    return n % 2 ? 2 * l[n / 2] : l[n / 2 - 1] + l[n / 2];
}

// Vergleichsform von Nation oder LTV: ohne Leerzeichen, groß.
inline std::string nationsschluessel(const std::string &s)
{
    std::string r;
    for (const char c : s)
        if (!std::isspace(static_cast<unsigned char>(c)))
            r += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

} // namespace tz::abweichung

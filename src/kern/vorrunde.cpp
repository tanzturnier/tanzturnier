#include "vorrunde.h"

#include <algorithm>
#include <cstdlib>

namespace tz {

Vorrundenergebnis werteVorrunde(const std::vector<std::vector<std::vector<int>>> &kreuze,
                                int /*gewuenscht*/)
{
    Vorrundenergebnis e;
    // Tänze können verschieden viele Zeilen haben (z. B. unvollständige
    // Eingabe). Starterzahl ist das Maximum; eine fehlende Zeile zählt wie
    // "kein Kreuz" (TSO F I 6.7.4: wer nicht antritt, erhält kein Kreuz).
    std::size_t groesste = 0;
    for (const auto &tanz : kreuze)
        groesste = std::max(groesste, tanz.size());
    const int n = static_cast<int>(groesste);
    e.kreuze.assign(n, 0);
    for (const auto &tanz : kreuze)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (int k : tanz[s])
                e.kreuze[s] += k ? 1 : 0;

    e.reihenfolge.resize(n);
    for (int i = 0; i < n; ++i)
        e.reihenfolge[i] = i;
    std::stable_sort(e.reihenfolge.begin(), e.reihenfolge.end(),
                     [&](int a, int b) { return e.kreuze[a] > e.kreuze[b]; });

    for (int k = 1; k <= n; ++k) {
        if (k == n || e.kreuze[e.reihenfolge[k - 1]] != e.kreuze[e.reihenfolge[k]])
            e.moeglicheSchnitte.push_back(k);
    }
    return e;
}

} // namespace tz

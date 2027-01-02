#include "videovorlagenwahl.h"

#include "kern/modell.h"

#include <algorithm>

namespace tz {

QString geltendeVideovorlage(const Turnier *t, const QString &gewaehlt, const std::function<bool(const QString &)> &kennt)
{
    if (t && !t->videovorlage.empty()) {
        const QString k = QString::fromStdString(t->videovorlage);
        if (k == QLatin1String("-"))
            return QString();
        if (kennt(k)) // gelöscht oder aus einer neueren Fassung: wie die Veranstaltung
            return k;
    }
    return kennt(gewaehlt) ? gewaehlt : QString();
}

QList<Videovorlage> mitAenderungen(QList<Videovorlage> jetzt, const QList<Videovorlage> &anfang, const QList<Videovorlage> &ergebnis)
{
    const auto finde = [](auto &liste, const QString &kennung) {
        return std::find_if(liste.begin(), liste.end(), [&kennung](const Videovorlage &x) { return x.kennung == kennung; });
    };
    for (const Videovorlage &alt : anfang)
        if (finde(ergebnis, alt.kennung) == ergebnis.end())
            jetzt.removeIf([&alt](const Videovorlage &x) { return x.kennung == alt.kennung; });
    for (const Videovorlage &neu : ergebnis) {
        const auto vorher = finde(anfang, neu.kennung);
        if (vorher != anfang.end() && *vorher == neu)
            continue; // unverändert
        if (const auto ziel = finde(jetzt, neu.kennung); ziel != jetzt.end())
            *ziel = neu;
        else
            jetzt << neu;
    }
    return jetzt;
}

} // namespace tz

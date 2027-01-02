#include "stichrundenzettel.h"

#include "kern/formation.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <algorithm>

namespace tz {

QString Stichrundenzettel::titel(const Stichrunde &s)
{
    switch (s.zweck) {
    case Stichrundenzweck::PlatzEins:
        return tr("Stichrunde um Platz %1").arg(std::max(1, s.platzVon));
    case Stichrundenzweck::Qualifikation:
        return tr("Platzierungsrunde zur Qualifikation");
    case Stichrundenzweck::Relegation:
        return tr("Platzierungsrunde zur Relegation");
    case Stichrundenzweck::Schnitt:
        return tr("Redance am Schnitt");
    default:
        return tr("Stichrunde zur Meisterschaftsqualifikation");
    }
}

QString Stichrundenzettel::richter(const Veranstaltung &v, const Stichrunde &s, int wertungsrichterId, int platz)
{
    const Wertungsrichter *w = findeWertungsrichter(v, wertungsrichterId);
    const QString kennung = QString::fromStdString(w && !w->kennung.empty() ? w->kennung : wrKennung(platz));
    QString gruppe; // Formation: wer unten, wer oben wertet
    for (const Wrgruppe &g : s.wrGruppen)
        if (std::find(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(), wertungsrichterId) != g.wertungsrichterIds.end())
            gruppe = QStringLiteral(" (%1)").arg(QString::fromStdString(gebieteText(g)));
    return kennung + (w ? QStringLiteral(" ") + QString::fromStdString(w->name) : QString()) + gruppe;
}

void passeWertungsfeldAn(Stichrunde &s, std::size_t taenze, std::size_t wertungsrichter)
{
    s.wertungen.resize(taenze);
    for (auto &tanz : s.wertungen) {
        tanz.resize(s.startnummern.size());
        for (auto &zeile : tanz)
            zeile.resize(wertungsrichter, 0);
    }
    for (std::size_t d = 0; d < s.wertungen.size(); ++d)
        for (int i : ausgefallenImTanz(s, d))
            s.wertungen[d][static_cast<std::size_t>(i)].assign(wertungsrichter, static_cast<int>(s.startnummern.size()));
}

} // namespace tz

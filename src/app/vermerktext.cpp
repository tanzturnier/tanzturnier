#include "vermerktext.h"

#include "anzeigenamen.h"

#include "kern/rundenvermerk.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

QStringList Vermerktext::wertung(const Turnier &t, const Runde &r)
{
    const auto grund = [](const std::string &s) { return s.empty() ? QString() : QStringLiteral(" – ") + QString::fromStdString(s); };
    const auto &taenze = effektiveTaenze(t, r);
    QStringList l;
    for (const Rundenausfall &a : r.ausfaelle) {
        const QString art = kernText(ausfallName(a.art));
        l << (a.abTanz >= static_cast<int>(taenze.size())
                  ? tr("Nr. %1: %2 nach der Runde%3").arg(a.startnummer).arg(art, grund(a.begruendung))
                  : tr("Nr. %1: %2 ab %3%4").arg(a.startnummer).arg(art).arg(anzeigeTanz(taenze[static_cast<std::size_t>(a.abTanz)])).arg(grund(a.begruendung)));
    }
    for (const Schrittvermerk &s : r.schrittvermerke)
        l << tr("Nr. %1: %2 wegen Schrittbegrenzung").arg(s.startnummer).arg(s.disqualifikation ? tr("Disqualifikation") : tr("Verwarnung"));
    for (const Trickvermerk &x : r.trickvermerke)
        l << (x.disqualifikation ? tr("Nr. %1: Disqualifikation wegen Trickbegrenzung") : tr("Nr. %1: Verwarnung wegen Trickbegrenzung")).arg(x.startnummer);
    for (const Verwarnung &x : r.verwarnungen)
        l << tr("Nr. %1: Verwarnung – %2").arg(x.startnummer).arg(QString::fromStdString(x.grund));
    return l;
}

QStringList Vermerktext::antritt(const Runde &r)
{
    QStringList l;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.sperre) {
            l << tr("✓ Nr. %1 vorläufig gesperrt, tritt nicht an").arg(a.startnummer);
        } else if (a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation) {
            const auto n = std::find_if(r.nachgerueckt.begin(), r.nachgerueckt.end(), [&](const Nachruecker &x) { return x.fuer == a.startnummer; });
            l << (n != r.nachgerueckt.end() ? tr("✓ Nr. %1 zurückgezogen, Nr. %2 rückt nach").arg(a.startnummer).arg(n->startnummer)
                                            : tr("✓ Nr. %1 zurückgezogen").arg(a.startnummer));
        }
    for (const Nachruecker &n : r.nachgerueckt)
        if (n.fuer == 0)
            l << tr("✓ Nr. %1 nachgerückt").arg(n.startnummer);
    return l;
}

} // namespace tz

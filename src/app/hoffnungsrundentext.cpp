#include "hoffnungsrundentext.h"

#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"

#include <QObject>

#include <algorithm>

namespace tz {

std::vector<int> kreuzsummenDerAktiven(const Turnier &t, const Runde &r)
{
    std::vector<int> summen;
    const std::vector<int> alle = kreuzsummenDerRunde(r), aktiv = aktiveStarter(t, r);
    for (std::size_t i = 0; i < alle.size() && i < r.startnummern.size(); ++i)
        if (std::find(aktiv.begin(), aktiv.end(), r.startnummern[i]) != aktiv.end())
            summen.push_back(alle[i]);
    std::sort(summen.rbegin(), summen.rend());
    return summen;
}

int kreuzeAmSchnitt(const std::vector<int> &summen, int anzahl)
{
    return static_cast<std::size_t>(anzahl) <= summen.size() ? summen[static_cast<std::size_t>(anzahl) - 1] : 0;
}

QString hoffnungsrundenfolge(const Hoffnungsrundenangebot &a, const Phase *phase, int direkt, int aufsteiger,
                             const std::function<QString(const QString &)> &starterwort)
{
    if (a.direkt.empty())
        return starterwort(QObject::tr("Keine Hoffnungsrunde möglich: Es gibt keinen Schnitt ohne Kreuzgleichheit, der mindestens zwei Paare "
                                       "direkt weiterbringt und mindestens zwei übrig lässt."));
    if (direkt == 0)
        return starterwort(QObject::tr("Zur Wahl stehen nur Zahlen, die keine Paare mit gleich vielen Kreuzen trennen."));
    QString text = starterwort(QObject::tr("%1 Paare tanzen die Hoffnungsrunde.")).arg(a.starter - direkt);
    if (aufsteiger <= 0)
        return text;
    text += u' ' + (aufsteiger == 1 ? QObject::tr("Jeder Wertungsrichter gibt je Tanz ein Kreuz.") : QObject::tr("Jeder Wertungsrichter gibt je Tanz %1 Kreuze.").arg(aufsteiger)) + u'\n';
    const bool endrunde = phase && kreuzschnittZurEndrunde(*phase, direkt + aufsteiger);
    text += starterwort(endrunde ? QObject::tr("Danach: Endrunde mit %1 Paaren.") : QObject::tr("Danach: Zwischenrunde mit %1 Paaren.")).arg(direkt + aufsteiger)
            + u' ' + QObject::tr("Bei Kreuzgleichheit in der Hoffnungsrunde können es mehr werden.");
    return text;
}

} // namespace tz

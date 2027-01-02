// Auswahl der Hoffnungsrunde (hoffnungsrundedialog.h) in Worten, ohne Oberfläche.
#pragma once

#include "kern/ablauf.h"

#include <QString>

#include <functional>
#include <vector>

namespace tz {

struct Phase;

// Kreuzsummen der Paare, die in der Runde noch dabei sind, größte zuerst.
std::vector<int> kreuzsummenDerAktiven(const Turnier &t, const Runde &r);

// Kreuzzahl, mit der das letzte der `anzahl` besten Paare weiterkommt; 0, wenn es so viele nicht gibt.
int kreuzeAmSchnitt(const std::vector<int> &summen, int anzahl);

// Was die Wahl bedeutet. `direkt` und `aufsteiger`: 0 = noch nicht gewählt; `phase`: Phase des Ablaufs, nullptr = unbekannt.
QString hoffnungsrundenfolge(const Hoffnungsrundenangebot &a, const Phase *phase, int direkt, int aufsteiger,
                             const std::function<QString(const QString &)> &starterwort);

} // namespace tz

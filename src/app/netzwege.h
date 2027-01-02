// Was Seiten und Dialoge über den Mehrplatzbetrieb wissen müssen: wer ein Turnier hält, was am
// Arbeitsplatz gesperrt ist, und die Aufträge an den Hauptrechner.
#pragma once

#include "fensterzugang.h"

namespace tz {

void verbindeNetzwege(const Fensterzugang &f); // trägt sie in f.kontext ein

} // namespace tz

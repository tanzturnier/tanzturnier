// „Veranstaltung prüfen“: vom Befund zur betroffenen Stelle.
#pragma once

namespace tz {

class Hauptfenster;
struct Veranstaltungsbefund;

void springeZumBefund(Hauptfenster &f, const Veranstaltungsbefund &b);

} // namespace tz

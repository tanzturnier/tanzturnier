// Ausfall und Ersatz eines Wertungsrichters während der Runden: Was ist von ihm schon erfasst, was wird gestrichen,
// und wie steht es im Turnierbericht? Rückfragen und Anzeige macht die Ablaufseite (app/ablaufseite.h); das
// Wertungsgericht selbst ändern die Funktionen in kern/ablauf.h.
#pragma once

#include "kern/modell.h"
#include "kern/sonderfaelle.h"

#include <optional>
#include <string>

namespace tz {

// Ist in dieser Runde von ihm schon etwas erfasst? Bei Kreuzsummen je Paar stecken seine Kreuze in jeder Summe.
bool hatGewertet(const Turnier &t, const Runde &r, int wertungsrichterId);
// Gilt ein Wechsel des Gerichts schon ab der laufenden Runde?
bool gerichtswechselAbLaufenderRunde(const Turnier &t);

// „B Alex Probe“; ohne Eintrag in der Veranstaltung die Id.
std::string richterImVermerk(const Veranstaltung &v, int wertungsrichterId);

// Streicht seine Wertungen in der laufenden Runde, die übrigen werten sie zu Ende. Rückgabe: Satz für den Vermerk,
// leer = nicht möglich (nichts geändert).
std::string streicheInLaufenderRunde(Turnier &t, int wertungsrichterId);
// Satz über die laufende Stichrunde, vor dem Wechsel zu fragen; leer = keine betroffen.
std::string stichrundenvermerk(const Turnier &t, int wertungsrichterId);

struct Ersatzvermerk {
    Ersatzregel regel = Ersatzregel::TurnierleiterDarf;
    int altId = 0, neuId = 0;
    std::string chairperson;    // nur NurDurchChairperson
    std::string entschiedenVon; // nur OhneChairperson
    std::string begruendung;
    std::string verstoesse;     // trotz dieser Regelverstöße eingesetzt
    bool begonnen = false;      // vor dem Wechsel: turnierHatBegonnen
    bool abDieserRunde = false; // vor dem Wechsel: gerichtswechselAbLaufenderRunde
};
std::string ersatzvermerk(const Veranstaltung &v, const Turnier &t, const Ersatzvermerk &e);

// Beginn des Vermerks über den Ausfall: wer, in welcher Runde, warum.
std::string ausfallvermerk(const Veranstaltung &v, const Turnier &t, int wertungsrichterId, const std::string &begruendung);
// Nimmt ihn ohne Ersatz aus dem Gericht, auf Wunsch auch aus der laufenden Runde. Rückgabe: Rest des Vermerks;
// nullopt = nicht möglich, es blieben zu wenige (nichts geändert).
std::optional<std::string> nimmOhneErsatzHeraus(const Veranstaltung &v, Turnier &t, int wertungsrichterId, bool auchLaufendeRunde,
                                                bool beiWdsfGemeldet);

} // namespace tz

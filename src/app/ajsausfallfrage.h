// Rückfragen zu Rückzug und Disqualifikation an der absoluten Wertung (ajsdialog.h). Ändert nichts.
#pragma once

#include "kern/modell.h"

#include <optional>
#include <string>

class QWidget;

namespace tz {

struct AjsAusfallwunsch {
    int startnummer = 0;
    bool zuruecknehmen = false; // vorhandenen Vermerk streichen; abTanz und art gelten dann nicht
    int abTanz = 0;
    Ausfallart art = Ausfallart::Aufgabe;
    std::string begruendung;
};

// Fragt Paar, Vorfall, Tanz und Begründung ab; nullopt: abgebrochen.
std::optional<AjsAusfallwunsch> frageAjsAusfall(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Runde &r);

} // namespace tz

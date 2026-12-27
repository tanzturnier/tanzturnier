// Feste Sperre des KI-Assistenten (ADR-37), ohne Einstellung: Was aus einem Vorschlag in die
// Veranstaltung kommt, darf nur die genannten Felder berühren. Verglichen wird die ganze
// Veranstaltung als JSON; neue Felder des Modells sind damit von selbst gesperrt.
// Kennt nur Kern und Daten, keine Oberfläche.
#pragma once

#include "assistentrechte.h"
#include "kern/modell.h"

#include <QString>

namespace tz {

// Leer = nur Erlaubtes ist anders; sonst der Name des ersten gesperrten Felds.
//   Video: `videovorlagen` darf um Einträge am Ende wachsen oder den letzten Eintrag der Rücknahme verlieren
//   (`ruecknahme`: Kennung der Vorlage, die verschwinden darf), `assistentProtokoll` darf am Ende wachsen.
QString gesperrteAenderung(const Veranstaltung &vorher, const Veranstaltung &nachher, Assistentbereich b, const std::string &ruecknahme = {});

} // namespace tz

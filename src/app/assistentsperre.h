// Feste Sperre des KI-Assistenten (ADR-37), ohne Einstellung: Was aus einem Vorschlag in die
// Veranstaltung kommt, darf nur die genannten Felder berühren. Verglichen wird die ganze
// Veranstaltung als JSON; neue Felder des Modells sind damit von selbst gesperrt.
// Kennt nur Kern und Daten, keine Oberfläche.
#pragma once

#include "assistentrechte.h"
#include "kern/modell.h"

#include <QList>
#include <QString>

namespace tz {

// Leer = nur Erlaubtes ist anders; sonst der Name des ersten gesperrten Felds.
//   Video: `videovorlagen` darf um Einträge am Ende wachsen oder den letzten Eintrag der Rücknahme verlieren
//   (`ruecknahme`: Kennung der Vorlage, die verschwinden darf), `assistentProtokoll` darf am Ende wachsen.
QString gesperrteAenderung(const Veranstaltung &vorher, const Veranstaltung &nachher, Assistentbereich b, const std::string &ruecknahme = {});

// Kennungen dessen, was mit einem Vorschlag der Vorbereitung dazukam.
struct Vorbereitungszugang {
    QList<int> flaechen, turniere, positionen;
};
// Vorbereitung: Flächen, Turniere und Planpositionen dürfen nur dazukommen, hinter allem Vorhandenen. Ein neues
// Turnier trägt nur Angaben der Ausschreibung und den Vermerk „Assistent“, keine Meldung, keine Runde, keine
// Turniernummer. Neue Planpositionen gehören zu Turnieren ohne Auslosung.
//   `ruecknahme`: Statt dessen verschwindet genau das Genannte, alles andere bleibt.
QString gesperrteVorbereitung(const Veranstaltung &vorher, const Veranstaltung &nachher, const Vorbereitungszugang *ruecknahme = nullptr);

} // namespace tz

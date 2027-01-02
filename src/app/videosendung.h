// Was auf Sendung steht, gegen das Modell geprüft, ohne Oberfläche: Was darf stehen bleiben, was
// geht nach einer Korrektur weg?
#pragma once

#include "videoszene.h"

#include <QString>

namespace tz {

// Die Einblendung auf Sendung und wozu sie beim Senden gehörte.
struct Sendestand {
    Videowahl wahl;
    Videoszene szene;
    int turnierId = 0; // 0 = ohne Kennung, dann gilt der Index
    int starterId = 0;
};

enum class Sendeurteil {
    Bleibt,
    Aktualisiert,     // neuer Stand in `szene`
    PlatzDa,          // Kiss and Cry: Der Platz ist als weitere Seite dazugekommen
    TurnierWeg,
    NichtDarstellbar, // Grund in `szene.hinweis`
    AndererStarter,
    PunkteGeaendert,
    DatenGeaendert,
};

struct Sendepruefung {
    Sendeurteil urteil = Sendeurteil::Bleibt;
    int turnier = -1; // jetziger Index des Turniers
    Videoszene szene;
};
Sendepruefung pruefeSendestand(const Veranstaltung &v, const Sendestand &s);

// Zeigen `a` und `b` als Einblendung `bild` dasselbe? `a` wurde schon gesendet.
bool gleicheSendung(Videobild bild, const Videowahl &a, const Videowahl &b);

} // namespace tz

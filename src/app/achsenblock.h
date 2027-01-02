// Daten der Zeitachse (zeitachse.h), ohne Oberfläche: Spalten und Blöcke eines Tages.
#pragma once

#include <QString>

#include <optional>

namespace tz {

struct Achsenspalte {
    int flaecheId = 0;
    QString titel;
    QString verspaetung;     // am Turniertag, "+12 min"; leer = keine Angabe
    bool verspaetet = false; // hervorheben
};
struct Achsenblock {
    int id = 0;
    int spalte = 0;
    QString titel;              // Turnier bzw. Titel des freien Blocks
    QString zeile;              // Runde
    QString hinweis;            // Hinweisfeld unter der Maus, alles ausgeschrieben
    int farbe = -1;             // Turnier in der Reihenfolge des Plans; -1 = freier Block
    int start = 0, dauer = 0;   // Sekunden ab Mitternacht bzw. Dauer
    std::optional<int> schatten; // veröffentlichter Beginn, wenn er abweicht
    bool fest = false;          // begonnen oder beendet
    enum class Lauf { Offen, Laeuft, Beendet } lauf = Lauf::Offen;
    bool entfallen = false;
    enum class Warnung { Keine, Weich, Hart } warnung = Warnung::Keine;
};

} // namespace tz

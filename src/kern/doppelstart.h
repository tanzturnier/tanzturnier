// Doppelstart (TSO F I 5.3, Anhang 6; Paket 1, 2026-12-21).
//
// Eigene Einstufung = Starter::startbuch zur Turnierart (Startgruppe, Startklasse,
// wie geliefert). Weicht die Startgruppe des Turniers davon ab, ist die Meldung
// ein Doppelstart; geprüft werden Startmatrix, ausgeschlossene Klassen (E) und
// Startklasse aus `regeln.doppelstart`. Ergebnis sind nur Hinweise, nichts
// wird gesperrt. Fehlt der Regelblock: „nicht prüfbar“. Ohne Startbuch keine
// Prüfung; „Einstufung unbekannt“ nur, wenn der Starter in derselben Turnierart
// in mehreren Startgruppen gemeldet ist. Equality-Paare prüft kern/equality.h
// (Altersgruppe nach Anhang 8, AP1.17). Die Auswertung bleibt unverändert.
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Startgruppe in Kurz- oder Langform („Kin. I“, „Jun. II“, „Jug.“, „Hgr. II“,
// „Sen. V“, „Junioren II“) → Name aus `bekannt` (Schreibweise der Regeldatei);
// "" wenn nicht zuzuordnen. Kinder I und II bleiben getrennt.
std::string startgruppeImRegelwerk(const std::string &gruppe, const std::vector<std::string> &bekannt);
// "Junioren II" → "Jun II", "Jugend" → "Jug", "Hauptgruppe II" → "Hgr II"; sonst unverändert.
std::string startgruppeKurz(const std::string &name);

// Buchstand des Starters zur Turnierart des Turniers mit Startgruppe; nullptr ohne.
const Startbuchstand *einstufungZurTurnierart(const Starter &s, const Turnier &t);

enum class Doppelstartart { KeinDoppelstart, Zulaessig, Unzulaessig, NichtPruefbar, EinstufungUnbekannt };

struct Doppelstartbefund {
    Doppelstartart art = Doppelstartart::KeinDoppelstart;
    std::string eigeneGruppe;                 // Kurzform, z. B. "Jun II" (leer ohne Startbuch)
    std::string satz;                         // Hauptsatz, z. B. „Doppelstart Jun II → Jugend zulässig (TSO F I 5.3.1)“
    std::vector<std::string> zusatz;          // strittig, Nachmeldung
    std::vector<std::string> klasse;          // Startklasse weicht ab (im Check-in zeigt das auch die Startbuch-Kontrolle)
    bool doppelstart() const
    {
        return art == Doppelstartart::Zulaessig || art == Doppelstartart::Unzulaessig || art == Doppelstartart::NichtPruefbar;
    }
    // Etwas, das die Turnierleitung ansehen sollte (nicht nur „zulässig“).
    bool auffaellig() const
    {
        return art == Doppelstartart::Unzulaessig || art == Doppelstartart::NichtPruefbar
               || art == Doppelstartart::EinstufungUnbekannt || !zusatz.empty() || !klasse.empty();
    }
};

Doppelstartbefund pruefeDoppelstart(const Veranstaltung &v, const Turnier &t, const Starter &s);

// Zeilen für die Anzeige, mit „Nr. N: “ davor. `mitZulaessig`: auch „zulässig“
// melden (Starterformular, Check-in); `mitKlasse`: Klassenhinweise mitliefern.
std::vector<std::string> doppelstarthinweise(const Veranstaltung &v, const Turnier &t, const Starter &s, int startnummer,
                                             bool mitZulaessig = true, bool mitKlasse = true);
// Hinweisliste vor dem Start / Check-in-Schritt: nur Auffälliges der startenden Meldungen.
std::vector<std::string> doppelstarthinweiseImTurnier(const Veranstaltung &v, const Turnier &t);
// Check-in-Dialog: alle Turniere des Bereichs (Klassenhinweise zeigt dort die
// Startbuch-Kontrolle; nur die Ausnahmen nach F I 7.1.12 kommen hier dazu).
std::vector<std::string> doppelstarthinweiseImBereich(const Veranstaltung &v, const Checkinbereich &b, int starterId);
// Mindestens eine Meldung des Starters ist ein Doppelstart (Kennzeichen in der Starterliste).
bool istDoppelstarter(const Veranstaltung &v, const Starter &s);

} // namespace tz

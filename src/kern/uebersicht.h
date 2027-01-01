// Zahlen für die Seite „Übersicht“: Vorbereitung (was fehlt noch?) und
// Turniertag (Stand der Abwicklung). Reines C++ ohne Oberfläche.
#pragma once

#include "modell.h"

#include <string>
#include <vector>

namespace tz {

struct Uebersichtsfilter {
    std::string tag;    // ISO, leer = alle Tage
    int flaecheId = -1; // -1 = alle, 0 = ohne (gültige) Fläche
};

struct Anteil {
    int fertig = 0;
    int gesamt = 0;
    bool operator==(const Anteil &) const = default;
};

// Turniere einer Fläche oder eines Tages nach Stand; Ausgefallene zählen nicht.
struct Standgruppe {
    int flaecheId = 0;  // bei Gruppen je Fläche
    std::string tag;    // bei Gruppen je Tag
    int erledigt = 0;
    int laufen = 0;
    int offen = 0;
    int ausgefallen = 0;
    int ohneTurnierende = 0; // Ergebnis da, aber nicht abgeschlossen; nicht in `erledigt` (R2-UX-4)
    int gesamt() const { return erledigt + ohneTurnierende + laufen + offen; }
};

// Eine Angabe der Vorbereitung: Turniere mit und ohne sie.
struct Angabe : Anteil {
    std::vector<int> fehlt; // Turnier-Indizes in Ablaufreihenfolge
};

// Anwesenheit der nicht abgemeldeten Meldungen.
struct Checkinstand : Anteil { // fertig = anwesend
    int fehlen = 0;            // als fehlend vermerkt
    int offen() const { return gesamt - fertig - fehlen; }
};

// Stand der Wertungen in der laufenden (Stich-)Runde.
struct Wertungsstand : Anteil {
    enum class Art {
        Keine,       // noch keine Runde
        Zettel,      // Wertungszettel je Wertungsrichter
        Stichrunde,  // Wertungszettel der offenen Stichrunde
        Kreuzsummen, // Summen je Paar
        Ajs,         // Zettel je Wertungsrichter und Tanz; gesamt 0: Festlegung unvollständig
        Unbekannt    // Wertungen da, Zettelstand nicht geführt (freie Rundenseite, alte Datei)
    };
    Art art = Art::Keine;
    bool vollstaendig() const { return gesamt > 0 && fertig == gesamt; }
};

struct Uebersicht {
    // Turnier-Indizes in Ablaufreihenfolge, ohne ausgefallene. Mitgeführte
    // Turniere einer Kombination stehen nur in den Zahlen je Stand (mit dem
    // Stand des führenden Turniers), nicht in diesen Listen.
    std::vector<int> turniere;
    std::vector<int> laufende;
    std::vector<int> naechste;
    std::vector<int> ohneTurnierende; // Ergebnis da, „Turnier abschließen“ fehlt noch; zählt nicht als erledigt
    int erledigt = 0;
    int laufen = 0;
    int offen = 0;
    int ausgefallen = 0;
    int unfertig = 0; // Turnierende offen, mit den mitgeführten
    int gesamt() const { return erledigt + unfertig + laufen + offen; }
    // Meldungen ohne abgemeldete; Starter und Vereine ohne Doppel.
    int starts = 0;
    int starter = 0;
    int vereine = 0;
    int nachmeldungen = 0;
    int wertungsrichter = 0; // zugeteilte, ohne Doppel
    Checkinstand eingecheckt;
    // Vorbereitung: je Turnier vorhanden? Wertungsgericht ab drei Wertungsrichtern.
    Angabe mitUhrzeit, mitFlaeche, mitMeldungen, mitWertungsgericht, mitTurnierleiter;
    Cent startgeldSoll = 0;
    Cent startgeldOffen = 0;
    std::vector<std::pair<std::string, int>> startsJeVerein; // meiste zuerst
    std::vector<Standgruppe> jeFlaeche;
    std::vector<Standgruppe> jeTag;
    // Zeitplan: je Fläche die Verspätung des zuletzt begonnenen Turniers oder,
    // wenn größer, die des ältesten fälligen; hier der größte Wert aller Flächen.
    // Begonnen zählt erst mit der ersten Runde, ein früher Beginn ist kein Vorsprung (mindestens 0).
    bool zeitplanBekannt = false;
    int verspaetung = 0;
    int verspaetungFlaeche = 0;
    // Steht für den Tag ein veröffentlichter Zeitplan, kommt die Verspätung seiner
    // Flächen aus der Prognose (kern/zeitplan.h) und kann negativ sein (vor dem Plan).
    bool verspaetungAusZeitplan = false;
    int faelligesTurnier = -1; // ≥ 0: Verspätung stammt von diesem fälligen Turnier
};

// `jetzt` (ISO 8601, Ortszeit) nur für fällige Turniere; leer = ohne.
Uebersicht berechneUebersicht(const Veranstaltung &v, const Uebersichtsfilter &f = {}, const std::string &jetzt = {});

Checkinstand checkinStand(const Turnier &t);
// Offene Stichrunde, sonst letzte Runde.
Wertungsstand wertungsStand(const Turnier &t);
// Sekunden seit 1970 (Ortszeit, ohne Zeitzone) aus ISO 8601
// „JJJJ-MM-TTThh:mm[:ss]…“; false, wenn nicht lesbar.
bool zeitpunktInSekunden(const std::string &zeit, long long *sekunden);
// Minuten von a bis b (ISO 8601 „JJJJ-MM-TTThh:mm…“); false, wenn nicht lesbar.
bool minutenZwischen(const std::string &a, const std::string &b, int *minuten);

} // namespace tz

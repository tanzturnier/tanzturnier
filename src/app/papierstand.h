// Was die Erfassung einer Kreuzrunde über den gedruckten Zettel weiß: Steht ein nicht angetretenes Paar darauf? Davon hängt ab, in
// welcher Zeile getippt wird. Das Programm rät nicht: ohne Antwort fragt es. Gilt für ablaufseite.h (Zettel) und tanzmaske.h und
// nur in dieser Sitzung; gespeichert wird nichts.
#pragma once

#include "kern/modell.h"

#include <map>
#include <optional>
#include <tuple>
#include <vector>

namespace tz {

class Papierstand {
public:
    static constexpr int kSummen = -1; // statt eines Tanzes: Spalte des Summenzettels

    // leer = unbekannt
    std::optional<bool> stehtDrauf(const Turnier &t, int startnummer) const;
    void setze(const Turnier &t, int startnummer, std::optional<bool> steht);
    // Wer in der laufenden Runde von Anfang an fehlt, in der Folge der Runde.
    static std::vector<int> nichtDabei(const Runde &r);
    int frage(const Turnier &t, const Runde &r) const; // erste Startnummer ohne Antwort, 0 = alles bekannt
    std::vector<int> ohneZeile(const Turnier &t, const Runde &r) const; // stehen nicht auf dem Zettel
    bool ohneZeile(const Turnier &t, const Runde &r, int starter) const;
    // Eines der Paare, bei denen sich die ausgedruckten Zettel unterscheiden (Zettelausdrucke::verschieden), fehlt auf diesem hier.
    bool zeileFehlt(const Turnier &t, const Runde &r, const std::vector<int> &verschiedene) const;
    void vergissAntworten(const Turnier &t); // neu gedruckt oder die Erfassung verlassen
    void raeumeAuf(const Turnier &t, const Runde &r); // Antworten zu Paaren, die wieder dabei sind

    // Eine Spalte (Wertungsrichter und Tanz) gilt mit den Zeilen, mit denen sie getippt wurde.
    void zeileGetippt(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz);
    void nummerGetippt(const Turnier &t, int wertungsrichterId, int tanz, bool leer); // Schnelleingabe: unabhängig von den Zeilen
    void uebernommen(const Turnier &t, int wertungsrichterId, int tanz);
    void vergissSpalten(const Turnier &t); // die Kreuze sind verworfen
    bool getippt(const Turnier &t, int wertungsrichterId, int tanz) const;
    bool zeilenEgal(const Turnier &t, int wertungsrichterId, int tanz) const; // nur mit Startnummern getippt oder schon übernommen
    // Mit anderen Zeilen getippt als jetzt bekannt: von vorn. `belegt`: Die Spalte hat Kreuze und ist noch nicht übernommen.
    bool veraltet(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz, bool belegt) const;

private:
    using Spalte = std::tuple<int, int, int, int>; // Turnier, Runde, Wertungsrichter, Tanz
    struct Getippt {
        bool egal = false;
        std::vector<int> ohne;
    };
    std::map<std::tuple<int, int, int>, bool> m_antworten; // Turnier, Runde, Startnummer
    std::map<Spalte, Getippt> m_spalten;
};

} // namespace tz

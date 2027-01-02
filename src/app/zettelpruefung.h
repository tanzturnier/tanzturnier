// Passt der abgetippte Zettel einer Kreuzrunde zum gedruckten? Ohne Oberfläche: Die Ablaufseite sagt, wie weit getippt
// ist, und zeigt die Texte. Was über den gedruckten Zettel bekannt ist, steht in papierstand.h.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QStringList>

#include <vector>

namespace tz {

class Papierstand;

class Zettelpruefung {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // Wie weit der Zettel in der Maske getippt ist.
    struct Tippstand {
        int letzteZeile = -1;
        bool blattVoll = false;
        bool bisEnde = false;     // bis zum letzten Feld getippt
        bool tasteZuviel = false; // danach kam noch eine Taste
        std::vector<int> verschiedene; // Startnummern, die nur auf einem Teil der gedruckten Zettel stehen (zettelausdrucke.h)
    };

    Zettelpruefung(const Turnier &t, const Runde &r, int wertungsrichterId, const Papierstand &papier);

    // Startnummer, zu der vor dem Tippen zu fragen ist, ob sie auf dem Zettel steht; 0 = keine.
    int papierfrage() const;
    bool leer() const; // kein Kreuz; in der Platzierungsrunde nie
    // Mit anderen Zeilen getippt als auf dem gedruckten Zettel; `tanz` -1 = in einem der Tänze.
    bool veraltet(int tanz = -1) const;
    // Zettel mit und ohne dieselbe Nummer auf einem Stapel: Nur bis zum letzten Feld getippt zeigt sich, ob die Zeilen stimmen.
    QString endeOffen(const Tippstand &s) const;
    // Alles, was vor dem Übernehmen zu prüfen ist. `papierOffen`: Die Frage nach dem Papier steht noch aus.
    QStringList abweichungen(const Tippstand &s, bool papierOffen) const;

private:
    std::size_t spalte() const; // hinter der letzten: nicht im Gericht der Runde
    const Turnier &m_t;
    const Runde &m_r;
    int m_id;
    const Papierstand &m_papier;
};

// Runde mit Kreuzsummen je Paar: Stand gegen die Sollzahl und was nicht mitzählt.
QString summenstand(const Turnier &t, const Runde &r);

} // namespace tz

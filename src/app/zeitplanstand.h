// Stand des Zeitplans in Worten, ohne Oberfläche: Entwurf oder veröffentlicht, Ergebnis der
// Regelprüfung, Rückfragen vor dem Veröffentlichen und Optimieren.
#pragma once

#include "kern/planoptimierung.h"
#include "kern/planregeln.h"
#include "zeitplantexte.h"

#include <vector>

namespace tz {

// Bedeutung eines Textes; die Farbe dazu setzt die Oberfläche.
enum class Planton { Gedaempft, Erfolg, Wartet, Fehler };

struct Standtext {
    QString text;
    Planton ton = Planton::Gedaempft;
};

// Eine geprüfte Regel in der Liste „Regeln im Zeitplan“.
struct Regelzeile {
    struct Befund {
        QString text;
        int positionId = 0;
        bool verstoss = false;
    };
    QString name, stand, fundstelle;
    Planton ton = Planton::Gedaempft; // Gedaempft: trifft im Plan nicht zu
    QList<Befund> befunde;
};

class Zeitplanstand {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    explicit Zeitplanstand(const Zeitplantexte &texte) : m_t(texte) {}

    bool leer() const; // an keinem Tag steht etwas
    // `minute`: Stand der Prognose, ISO 8601.
    Standtext stand(bool ohneTage, const std::string &minute) const;

    Standtext regelknopf(const std::vector<Regelergebnis> &pruefung) const;
    Standtext regelstand(const std::vector<Regelergebnis> &pruefung) const;
    QList<Regelzeile> regelzeilen(const std::vector<Regelergebnis> &pruefung) const;

    QString frageVeroeffentlichen() const;
    QString ohneVerbesserung(const Planoptimierung &o) const;
    QString frageOptimieren(const Planoptimierung &o) const;

private:
    bool ohneBeginn() const; // ein belegter Tag ohne Beginn
    static QString hinweise(int zahl);
    QString leerlauf(const Planoptimierung &o) const;
    QStringList festeUhrzeiten(const Planoptimierung &o) const;
    Regelzeile regelzeile(const Regelergebnis &r) const;

    const Zeitplantexte m_t;
};

} // namespace tz

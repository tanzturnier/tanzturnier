// Wechsel in der Turnierleitung während des Turniers (TSO D 2.2, WDSF, TAF): Ist eine Begründung nötig, wonach wird
// gefragt, und was steht danach im Turnierbericht? Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QString>

#include <string>
#include <vector>

namespace tz {

class Leitungswechsel {
public:
    Leitungswechsel(const Veranstaltung &v, const Turnier &t, const Rollen &neu);

    bool begruendungNoetig() const { return !m_hinweise.empty() || !m_doppelt.empty(); }
    QString frage() const;
    std::string vermerk(const QString &begruendung) const;

private:
    std::string name(int id) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    Rollen m_neu;
    bool m_d22; // D 2.2 nennt die Chairperson nicht
    std::vector<std::string> m_hinweise;
    // R4-BC-1: Übernimmt während des Turniers jemand die Leitung, der hier wertet, gehört auch das in Frage und Bericht.
    std::vector<std::string> m_doppelt;
};

} // namespace tz

// Hinweise zum Zeitplan, ohne Oberfläche: Regelverstöße, Überschneidungen, Abweichungen von den
// Meldungen und Turnierdaten, je mit dem Block und, wo es einen gibt, dem Vorschlag dazu.
#pragma once

#include "kern/planregeln.h"
#include "zeitplantexte.h"

#include <vector>

namespace tz {

class Zeitplanhinweise {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    Zeitplanhinweise(const Zeitplantexte &texte, const std::vector<Regelergebnis> &pruefung);

    // Zuerst `zeilen()` Einträge mit Text in der Folge der Liste, dahinter Kennzeichen ohne Text an weiteren Blöcken.
    const QList<Planhinweis> &liste() const { return m_liste; }
    int zeilen() const { return m_zeilen; }
    int ernst() const; // schwerster Eintrag mit Text, Planhinweis::Art
    static QString zeile(const Planhinweis &h); // „Achtung: …“

private:
    void nimmRegeln(const std::vector<Regelergebnis> &pruefung);
    void nimmUeberschneidungen();
    QString ueberschneidung(const Planueberschneidung &u) const;
    void nimmAbweichungen();
    void nimmAufteilungen();
    void nimmTurnierdaten();
    QString andereAngaben(const Turnier &t, const Zeitplantag &plan) const;
    void ordne();

    const Zeitplantexte m_t;
    QList<Planhinweis> m_liste;
    int m_zeilen = 0;
};

} // namespace tz

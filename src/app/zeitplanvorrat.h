// Vorrat des Zeitplans, ohne Oberfläche: was noch nicht eingeplant ist und die freien Blöcke.
#pragma once

#include "zeitplantexte.h"

#include <QByteArray>

namespace tz {

struct Vorratseintrag {
    QString text;
    QByteArray nutzlast; // zum Ziehen und Einplanen, siehe kZeitplanMime (zeitachse.h); leer = nicht wählbar
    QString hilfe;       // leer: der Text
    bool gedaempft = false;
    bool offen = false; // aufgeklappt
    QList<Vorratseintrag> kinder;
};

class Zeitplanvorrat {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    explicit Zeitplanvorrat(const Zeitplantexte &texte);

    const QList<Vorratseintrag> &eintraege() const { return m_eintraege; } // zuletzt die freien Blöcke
    int offen() const { return m_offen; }                                 // Turniere, von denen etwas fehlt
    int ganze() const { return m_ganze; }                                 // davon noch gar nicht eingeplant
    QString reiter() const;

private:
    void nimmAuf(const Turnier &t, int index);
    Vorratseintrag runde(const Turnier &t, const Zeitplanposition &p, const std::vector<Planrunde> &runden) const;
    static Vorratseintrag freieBloecke();

    const Zeitplantexte m_t;
    QList<Vorratseintrag> m_eintraege;
    int m_offen = 0, m_ganze = 0;
};

} // namespace tz

// Platzierungsrunde auf der Seite „Endrunde“ in Worten und die Prüfung der eingegebenen Plätze, ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

#include <vector>

namespace tz {

// Plätze eines Wertungsrichters in einem Tanz: Jeder Platz von 1 bis zur Zahl der Paare kommt genau einmal vor.
class Platzpruefung {
public:
    // plaetze[paar][wertungsrichter]; 0 = noch offen
    Platzpruefung(const std::vector<std::vector<int>> &plaetze, std::size_t wertungsrichter);

    const std::vector<int> &fehlt() const { return m_fehlt; }
    const std::vector<int> &doppelt() const { return m_doppelt; }
    bool istDoppelt(std::size_t paar) const; // Der Platz dieses Paares ist mehrfach vergeben.
    bool fertig() const { return m_fehlt.empty() && m_doppelt.empty(); }

private:
    bool gueltig(int platz) const { return platz >= 1 && platz < static_cast<int>(m_anzahl.size()); }

    std::vector<int> m_spalte;
    std::vector<int> m_anzahl; // je Platz, [0] unbenutzt
    std::vector<int> m_fehlt, m_doppelt;
};

class Endrundentext {
    Q_DECLARE_TR_FUNCTIONS(tz::EndrundeSeite)
public:
    // `r`: gezeigte Platzierungsrunde, nullptr = noch keine angelegt
    Endrundentext(const Veranstaltung &v, const Turnier &t, const Runde *r) : m_v(v), m_t(t), m_r(r) {}

    QString bedienung(bool gesperrt) const;
    QString umfang() const;       // Paare, Wertungsrichter, Tänze und was davon fehlt
    QString anlegenKnopf() const;
    QString nochKeine() const;
    // Spaltenkopf eines Wertungsrichters
    static QString pruefhinweis(const QString &richter, const Platzpruefung &p);
    static QString neuAnlegen(int wertungen); // Was beim Ersetzen der vorhandenen Endrunde verloren geht

private:
    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde *m_r;
};

// Wer eine neu angelegte Endrunde tanzt, oder warum sie sich nicht anlegen lässt.
struct Endrundenstarter {
    std::vector<int> nummern;
    QString hindernis;         // nicht leer: geht so nicht
    bool ersteRunde = false;   // Noch gar keine Runde: Der Ablauf beginnt mit der ersten (beginneMitErsterRunde).
};
Endrundenstarter endrundenstarter(const Veranstaltung &v, const Turnier &t);

} // namespace tz

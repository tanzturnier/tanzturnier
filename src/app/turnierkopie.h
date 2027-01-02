// „Zuteilung kopieren“ und „Turnierleitung kopieren“: welche Rollen und welche Turniere zur Wahl stehen und was beim
// Übernehmen geschieht. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"
#include "kern/personalplan.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <utility>
#include <vector>

namespace tz {

QString rollenname(const Turnier &t, Planrolle r);

class Turnierkopie {
    Q_DECLARE_TR_FUNCTIONS(tz::TurnierSeite)
public:
    struct Rolle {
        Planrolle rolle;
        QString name;
        QStringList personen;
    };
    struct Ziel {
        int turnierId = 0;
        QString text;
        QString hinweis;
        bool begonnen = false; // behält Wertungsgericht (TSO D 8.2) und Turnierleitung (D 2.2): nicht wählbar
    };

    // `leitung`: nur die Turnierleitung, sonst die Wertungsrichter (Turnierleitung auf Wunsch)
    Turnierkopie(const Veranstaltung &v, int quelle, bool leitung);

    QString titel() const;
    QString kopf() const;
    const std::vector<Rolle> &rollen() const { return m_rollen; } // nur besetzte: Eine leere würde im Ziel nichts ändern.
    std::vector<Planrolle> besetzt() const;
    QString mitLeitung() const; // Beschriftung „Turnierleitung mitkopieren (…)“
    const std::vector<Ziel> &ziele() const { return m_ziele; }
    bool rolleFehlt() const { return m_rolleFehlt; } // ein wählbares Ziel kennt eine der Rollen nicht

private:
    void sammleRollen();
    void sammleZiele();

    const Veranstaltung &m_v;
    int m_quelle;
    bool m_leitung;
    std::vector<Rolle> m_rollen;
    std::vector<Ziel> m_ziele;
    bool m_rolleFehlt = false;
};

// Rollen der Ziele vor dem Kopieren: Stelle des Turniers und ihre Rollen
using Rollenstand = std::vector<std::pair<int, Rollen>>;

// Sucht Quelle und Ziele über die Turnier-IDs (im Netz kann ein neuer Stand gekommen sein) und kopiert. Leer, `kopiert`
// false = Quelle verschwunden oder kein Ziel gewählt.
struct Kopierergebnis {
    bool kopiert = false;
    Rollenstand vorher;
};
Kopierergebnis kopiereInTurniere(Veranstaltung &v, int vonId, const std::vector<int> &nachIds, const std::vector<Planrolle> &rollen,
                                 bool nurLeitung);

// Wer durch das Kopieren neu als Turnierleiter, Beisitzer oder Chairperson eingetragen ist (R4-DTV-Z-02)
struct Neueintrag {
    int turnier = 0; // Stelle
    Planrolle rolle;
    const Funktionaer *person = nullptr;
};
std::vector<Neueintrag> neuInDerLeitung(const Veranstaltung &v, const Rollenstand &vorher);

// Auswahl mehrerer Personen: Wer schon eingetragen ist, behält seinen Platz in der Reihenfolge, neue kommen dahinter.
std::vector<int> mitBisherigerFolge(const std::vector<int> &bisher, const std::vector<int> &gewaehlt);

} // namespace tz

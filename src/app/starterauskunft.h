// Auskunft über einen Starter für die Seite „Starter“: Hinweise zu Equality, Doppelstart und Startbuch, ob sich die
// Teilnahme an einem Turnier ändern lässt, und die einheitliche Startnummer. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

namespace tz {

class Starterauskunft {
    Q_DECLARE_TR_FUNCTIONS(tz::StarterSeite)
public:
    Starterauskunft(const Veranstaltung &v, const Starter &s) : m_v(v), m_s(s) {}

    // Equality: Zulassung der gemeldeten Turniere (Hinweis, keine Sperre; TSO 2027 Anhang 8). Doppelstart (TSO F I 5.3):
    // je gemeldetem Turnier mit abweichender Startgruppe. Dazu der Stand des Startbuchs.
    QStringList hinweise() const;
    bool mitStartbuch() const; // steht ein Startbuchstand da, der sich verwerfen lässt?
    // Warum sich die Teilnahme nicht ändern lässt; leer = geht. `melden`: an- statt abmelden.
    QString teilnahmeAbgelehnt(int turnier, bool melden) const;

private:
    QString mitTurnier(int turnier, const std::string &hinweis) const;
    QStringList equalityHinweise() const;
    QStringList doppelstartHinweise() const;
    QString startbuchText(const Startbuchstand &b) const;

    const Veranstaltung &m_v;
    const Starter &m_s;
};

// Einheitliche Startnummer; 0 = keine, nur ohne Meldung. false: vergeben oder nötig, nichts geändert.
bool setzeEinheitlicheNummer(Veranstaltung &v, Starter &s, int nummer);

} // namespace tz

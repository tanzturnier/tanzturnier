// Stich- und Platzierungsrunden in Worten: was die Knöpfe am Ergebnis sagen, der Stand darunter und die Fragen beim Ansetzen.
// Ohne Fenster, damit es sich allein prüfen lässt.
#pragma once

#include "kern/modell.h"
#include "kern/stichrunde.h"

#include <QCoreApplication>
#include <QStringList>

namespace tz {

class Stichrundentext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    struct Knopf {
        bool sichtbar = false;
        bool haupt = false; // der nächste Handgriff
        QString text;
        QString tip;
    };
    struct Frage {
        QString text;
        QString ja; // Beschriftung des Knopfs
    };
    Stichrundentext(const Veranstaltung &v, const Turnier &t);

    static QString name(Stichrundenzweck zweck, int platz);
    Knopf platzEins() const;       // Stichrunde um Platz 1 (Formation: auch weitere)
    Knopf meisterschaft() const;   // Meisterschaftsqualifikation, JMC-Platzierungsrunde und Relegation
    QStringList stand() const;     // Ergebnisse der Stichrunden, Relegation und Platzziffern
    // Nach den Regeln des Ablaufs angeordnet, keine Wahl des Veranstalters (Formation G I 15.4).
    Frage pflicht(const Stichrundenanlass &a) const;
    Frage zurMeisterschaft(const Stichrundenanlass &a) const;
    // Geteilter Platz 1, über den jemand entscheidet.
    QString gleichstand(const Stichrundenanlass &a) const;

private:
    QString regelsatz(const std::string &deutsch) const;
    bool ausgewertet(int index) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
};

} // namespace tz

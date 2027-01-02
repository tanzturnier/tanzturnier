// Auslosung und Startfolge einer Runde als HTML für die Ablaufseite. Ohne Oberfläche: Farben und Schriftgröße gibt sie vor.
#pragma once

#include "kern/auslosung.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QStringList>

#include <functional>
#include <vector>

namespace tz {

QString nummernText(const std::vector<int> &nummern, const QString &trenner);
int gruppenzahl(const Auslosung &a); // die meisten in einem Tanz

class Auslosungstext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    struct Stil {
        QString gross;     // Schriftgröße dessen, was angesagt wird: „16.9pt“
        QString gedaempft; // Farben: „#808080“
        QString fehler;
    };
    Auslosungstext(const Veranstaltung &v, const Turnier &t, Stil stil) : m_v(v), m_t(t), m_stil(std::move(stil)) {}

    QString gross(const QString &html) const;
    static QStringList begegnungen(const Runde &r); // K.-o.: „Battle 1: 101 gegen 102“
    // Gruppen je Tanz: bis vier nebeneinander, mehr untereinander (sonst wird es zu schmal).
    QString auslosung(const Runde &r) const;
    // Alles zur laufenden Runde: Gruppen, Startfolge oder Tanzfolge, dazu was fehlt oder nicht mehr passt. `gruppen`: gewählte
    // Gruppenzahl, solange nicht gelost ist.
    QString runde(int gruppen, const std::function<QString(int)> &richter) const;
    // Gemischte Paare mit dem Partnerturnier (Partnerlosung).
    QString partner(const Turnier &anderes, const Runde &r) const;
    // Startfolge und WR-Gruppen einer Runde mit Einzelvorträgen.
    QString vortraege(const Runde &r, const std::function<QString(int)> &richter) const;
    // Startfolge als Liste: Folge, Startnummer, Name.
    QString startfolge(const std::vector<int> &folge) const;
    // Je Solotanz eine Spalte: Folge, Startnummer, Name; mehr als zwei Tänze laufen untereinander weiter.
    QString solofolgen(const Runde &r) const;

private:
    QString fehler(const QString &text) const;
    QString finale(const Runde &r) const;                          // Tänze in ihrer Folge, Solotänze und Duelle
    QString solotaenzeVorbelegt(const Runde &r) const;             // wonach sie vorbelegt sind, mit Bitte zu vergleichen
    QString mitPartnern(const QString &los, const Runde &r) const; // Partnerlosung davor oder statt der Gruppen
    const Veranstaltung &m_v;
    const Turnier &m_t;
    Stil m_stil;
};

} // namespace tz

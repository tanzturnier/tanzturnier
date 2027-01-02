// Die Qualifikation in Worten: Ausgang je Paar, Auswahl des Schnitts und was danach angelegt wird.
// Ohne Fenster, damit es sich allein prüfen lässt.
#pragma once

#include "kern/ablauf.h"
#include "kern/modell.h"
#include "kern/qualifikation.h"

#include <QCoreApplication>
#include <QString>

#include <vector>

namespace tz {

class Qualifikationstext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // Das Turnier muss in einer Auswahlrunde stehen; für weiter() genügt irgendeine.
    Qualifikationstext(const Veranstaltung &v, const Turnier &t);

    // Ausgang in Worten, nicht nur als Farbe; am Schnitt gleichstehende Paare mit Grund.
    QString ausgang(const Qualifikationszeile &q) const;
    QString gleichstand(const Qualifikationszeile &q, const std::vector<Qualifikationszeile> &zeilen) const; // Erklärung dazu, sonst leer
    QString schnitt(const Schnittoption &o) const;                                                           // Eintrag der Auswahl
    QString redance(int grenze) const; // Knopf „Redance am Schnitt …“; leer = keiner
    // Hoffnungsrunde nach einer Korrektur: wo es hängt und wie weiter.
    QString schnittPasstNicht(const std::vector<Qualifikationszeile> &zeilen) const;
    QString weiter() const; // Knopf „Weiter“

private:
    QString regelsatz(const QString &deutsch) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
    int m_ri;
};

} // namespace tz

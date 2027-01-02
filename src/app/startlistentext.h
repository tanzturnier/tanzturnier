// Startliste eines Turniers: Hinweise unter der Tabelle, Sperrgründe und das Übernehmen geänderter Zellen. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

#include <string>

namespace tz {

class Startlistentext {
    Q_DECLARE_TR_FUNCTIONS(tz::StartlisteSeite)
public:
    Startlistentext(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t) {}

    bool nummerDoppelt(int startnummer) const;
    QString zaehler() const;
    QString hinweise() const; // je Zeile ein Hinweis
    // Auswahl der Setzung: woher sie kommt und warum sie sich nicht mehr ändern lässt
    QString setzungshinweis(const Meldung &m) const;
    // Warum sich die Startnummer nicht setzen lässt; `zahl`: Die Eingabe ist eine ganze Zahl.
    QString nummerAbgelehnt(bool zahl, int nummer) const;

private:
    const Veranstaltung &m_v;
    const Turnier &m_t;
};

// Darf die Meldung so geändert werden (Anwesenheit, Abmeldung)? Satz des Kerns; leer = ja.
std::string meldungGesperrt(const Veranstaltung &v, const Turnier &t, const Meldung &alt, const Meldung &neu);

// Spalte 1 bis 3 der Startliste (Partner/Einzel/Team, Partnerin, Verein) in den Starter übernehmen. Lizenznummern bleiben.
void uebernimmStarterzelle(Starter &s, int spalte, const QString &text);

} // namespace tz

// Zuteilung der Wertungsrichter zu einem Turnier, ohne Oberfläche: neue Zuteilung nach dem Ankreuzen, Vermerk einer
// Berichtigung nach Turnierbeginn und Warnungen zum Wertungsgericht.
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"
#include "kern/sonderfaelle.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <string>
#include <vector>

namespace tz {

// Zuteilung, nachdem `id` an- oder abgewählt ist, in der Reihenfolge der zentralen Liste
std::vector<int> zuteilungMit(const Veranstaltung &v, const Turnier &t, int id, bool an);
// Satz für den Turnierbericht: falsche Zuteilung vor der ersten Erfassung berichtigt, kein Austausch
std::string berichtigungsvermerk(const Veranstaltung &v, const Turnier &t, int id, bool an, const QString &grund);

class Zuteilungswarnung {
    Q_DECLARE_TR_FUNCTIONS(tz::TurnierSeite)
public:
    // `art`: Wettbewerbsart des Turniers im Regelwerk, nullptr = unbekannt
    Zuteilungswarnung(const Veranstaltung &v, const Turnier &t, const Wettbewerbsart *art);
    QStringList texte() const;

private:
    QStringList zurAnzahl() const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    int m_minimum = 3;
    QString m_form;
    WrZahlPruefung m_zahl;
};

} // namespace tz

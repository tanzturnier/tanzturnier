// Vorbereitung der Erfassung einer Stichrunde (stichrundendialog.h), ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

namespace tz {

class Stichrundenzettel {
    Q_DECLARE_TR_FUNCTIONS(tz::StichrundenDialog)
public:
    static QString titel(const Stichrunde &s);
    // Eintrag der Auswahl „Zettel von“: Kennung, Name und bei Formationen das Gebiet. `platz` = Stelle im Wertungsgericht.
    static QString richter(const Veranstaltung &v, const Stichrunde &s, int wertungsrichterId, int platz);
};

// Altbestand oder geänderte Besetzung: Wertungsfeld passend anlegen. Ausgefallene stehen danach überall auf dem letzten
// Platz, auch bei Wertungsrichtern, die dazukamen.
void passeWertungsfeldAn(Stichrunde &s, std::size_t taenze, std::size_t wertungsrichter);

} // namespace tz

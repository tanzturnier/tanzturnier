// Webserver des Turnierbüros im Betrieb: Port suchen, Digi-App anbieten, Änderungen gesammelt
// weiterreichen, Bilder der Zeitplan-Displays und die Adresse in der Statuszeile.
#pragma once

#include "fensterzugang.h"
#include "server/digisuche.h"

class QPushButton;
class QTimer;

namespace tz {

class Webserver;

class Serverbetrieb {
public:
    Serverbetrieb(const Fensterzugang &fenster, Webserver &server);

    QPushButton *anzeige() const { return m_adresse; } // für die Statuszeile, öffnet die Seite im Browser
    bool starte();                                // false = kein Port frei
    void reicheWeiter();                          // entprellt
    void reicheSofortWeiter();                    // und verwirft, was noch ansteht
    void ladeAnzeigebilderNeu();                  // Logo und Sponsoren der Zeitplan-Displays
    static QString webadresse(const Webserver &server); // leer = läuft nicht

private:
    Fensterzugang m_f;
    Webserver &m_server;
    DigiSuche m_digiSuche; // die Digi-App findet diesen Rechner von selbst
    QPushButton *m_adresse;
    QTimer *m_takt;
};

} // namespace tz

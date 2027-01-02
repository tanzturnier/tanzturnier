// Stände anderer Rechner im Hauptfenster und seinen Nebenfenstern zeigen, ohne eine laufende Eingabe zu
// stören, und Änderungen am Arbeitsplatz an den Hauptrechner geben. Ins Modell übernimmt `Netzuebernahme`.
#pragma once

#include "fensterzugang.h"
#include "seitenwahl.h"

#include <QList>
#include <QObject>

namespace tz {

class Arbeitsseiten;
class Checkinbetrieb;
class Druckwege;
class Seitenbereiche;
class Serverbetrieb;
class Turnierfensterliste;
class Veranstaltungsdatei;
class Videobetrieb;
class Webserver;

class Netzansicht final : public QObject {
public:
    struct Teile {
        Arbeitsseiten *seiten;
        Seitenbereiche *bereiche;
        Turnierfensterliste *fenster;
        Checkinbetrieb *checkin;
        Druckwege *druck;
        Veranstaltungsdatei *datei;
        Videobetrieb *video;
        Serverbetrieb *serverbetrieb;
        Webserver &server;
    };
    struct Wege {
        std::function<Seitenwahl()> seitenwahl;
        std::function<void(const Seitenwahl &)> zeigeWieder;
        std::function<void()> leisteNachziehen, titelNachziehen, offeneListeNeu;
        std::function<void()> regelwerkWaehlen;
        std::function<void()> arbeitsbereichZeigen; // samt Menüs für „nur Ansicht“
        std::function<QString()> nurAnsichtText;
    };
    Netzansicht(const Fensterzugang &fenster, const Teile &teile, Wege wege);

    void uebernehme(const Veranstaltung &empfangen); // Arbeitsplatz: Stand vom Hauptrechner; die gewählte Seite bleibt
    void bearbeitetAmArbeitsplatz();
    void zeigeTurnierNeu(int turnierId);
    void zeigeStartlisteNeu();

private:
    Netzbetrieb *betrieb() const; // nullptr, solange der Mehrplatzbetrieb aus ist
    void zieheFensterNach(const QList<int> &vorher);
    void uebernehmeNebenEingabe(const Veranstaltung &v, const Seitenwahl &gezeigt, const QList<int> &vorher);

    Fensterzugang m_f;
    Teile m_t;
    Wege m_wege;
};

} // namespace tz

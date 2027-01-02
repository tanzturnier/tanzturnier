// Die Menüs „Datei“, „Turnier“ und „Drucken“ und welche ihrer Punkte gerade gehen.
#pragma once

#include "fensterzugang.h"

#include <QList>
#include <QObject>

class QAction;
class QMenu;
class QMenuBar;

namespace tz {

class Ausgaben;
class Checkinbetrieb;
class Druckwege;
class Verbandsaktionen;

class Hauptmenue final : public QObject {
public:
    struct Teile {
        Ausgaben *ausgaben;
        Checkinbetrieb *checkin;
        Druckwege *druck;
        Verbandsaktionen *verband;
    };
    struct Wege {
        std::function<void()> veranstaltungWechseln, oeffnen, speichern, speichernUnter, sicherungen, spracheWechseln;
        std::function<void()> neuesTurnier, pruefen, startgelder, video;
        std::function<void(QMenu *)> fuelleOeffnen; // „Turnier öffnen“
        std::function<QString()> ordner;            // Startordner der Dateidialoge
    };
    Hauptmenue(const Fensterzugang &fenster, QMenuBar *leiste, Teile teile, Wege wege);

    void baueDatei();
    void baueTurnier();
    void baueDruck();

    // offen: eine Veranstaltung ist geöffnet. nurLesen: Arbeitsplatz oder abgelöster
    // Hauptrechner, dort bleiben nur Drucken und der Webseiten-Export.
    void schalte(bool offen, bool nurLesen);

private:
    void baueProgrammeintraege(QMenu *datei);
    void setzeChairKennwort();
    void zeigeLigatabelle();
    void zeigeSerienwertung();

    Fensterzugang m_f;
    QMenuBar *m_leiste;
    Teile m_teile;
    Wege m_wege;
    QList<QAction *> m_arbeit;   // bearbeiten die geöffnete Veranstaltung
    QList<QAction *> m_lesend;   // davon: lesen nur
    QList<QAction *> m_offen;    // brauchen nur eine geöffnete Veranstaltung (Check-in, Startgeld)
    QList<QAction *> m_designer; // ändern die Veranstaltung: nicht am Arbeitsplatz „nur Ansicht“
    QAction *m_video = nullptr;
};

} // namespace tz

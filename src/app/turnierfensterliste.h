// Die offenen Turnierfenster und ihr Abgleich mit dem Hauptfenster: Wer etwas ändert,
// behält seine Ansicht, alle anderen ziehen kurz danach nach.
#pragma once

#include "fensterzugang.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>

class QTimer;

namespace tz {

class TurnierFenster;

class Turnierfensterliste final : public QObject {
public:
    struct Wege {
        std::function<void()> listeNeu;               // „Offene Turniere“ in der Seitenleiste
        std::function<void()> seiteNeu;               // die gezeigte Seite nachladen
        std::function<void()> nebenfensterNachziehen; // Check-in, Video
    };
    Turnierfensterliste(const Fensterzugang &fenster, Wege wege);

    TurnierFenster *oeffne(int turnier); // Index; holt das schon offene nach vorn
    QList<TurnierFenster *> alle() const;
    TurnierFenster *aktives() const; // zuletzt geöffnet oder geholt und noch sichtbar
    void schliesse();

    void aenderungAus(TurnierFenster *f);
    TurnierFenster *quelle() const { return m_quelle; } // aus diesem Fenster kommt die Änderung gerade

    void nachAenderung();   // aus quelle(), sonst aus dem Hauptfenster
    void ausHauptfenster();
    void alleNachziehen() { m_quellen.clear(); } // die Änderung kam von außen
    void stosseAn();
    void abgleichen();

private:
    bool netzAn() const;

    Fensterzugang m_f;
    Wege m_wege;
    QList<QPointer<TurnierFenster>> m_fenster;
    QPointer<TurnierFenster> m_aktives;
    QTimer *m_takt;
    QSet<TurnierFenster *> m_quellen; // Fenster, aus denen Änderungen kamen
    bool m_ausHaupt = false;
    TurnierFenster *m_quelle = nullptr;
};

} // namespace tz

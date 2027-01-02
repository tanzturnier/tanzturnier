// Die beiden Listen unter der Tabelle des Zeitplans: Vorrat (noch nicht eingeplant) und Hinweise, je mit ihren Knöpfen.
#pragma once

#include "zeitplantexte.h"

#include <QByteArray>
#include <QWidget>

#include <functional>

class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace tz {

class Zeitplanhinweise;
class Zeitplanvorrat;
struct Vorratseintrag;

// Beide ohne Q_OBJECT, mit den Übersetzungen der Seite „Zeitplan“.
class Vorratsansicht : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    struct Handlungen {
        std::function<void(const QList<int> &ids)> zurueck; // Blöcke aus der Zeitachse hierher gezogen
        std::function<void()> planeEin, planeAlleEin;
    };
    explicit Vorratsansicht(Handlungen h);

    void fuelle(const Zeitplanvorrat &vorrat);
    QByteArray gewaehlt() const; // Nutzlast, leer = nichts gewählt
    QTreeWidget *liste() const { return m_liste; }

private:
    QTreeWidgetItem *zeile(QTreeWidgetItem *eltern, const Vorratseintrag &e, const QByteArray &gewaehlt);

    const Handlungen m_h;
    QTreeWidget *m_liste = nullptr;
    QPushButton *m_einplanen = nullptr, *m_alle = nullptr;
};

class Hinweisansicht : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    struct Handlungen {
        std::function<bool(int positionId)> zeigeBlock; // true: Der gezeigte Tag hat gewechselt, die Liste ist neu gefüllt.
        std::function<void(const Planhinweis &)> uebernimm;
    };
    explicit Hinweisansicht(Handlungen h);

    void fuelle(const Zeitplanhinweise &hinweise);
    const QList<Planhinweis> &eintraege() const { return m_eintraege; }
    QTreeWidget *liste() const { return m_liste; }

private:
    void zeigeGewaehlten();
    void uebernimmVorschlag();
    void zeigeKnopf(const Planhinweis *h);

    const Handlungen m_h;
    QTreeWidget *m_liste = nullptr;
    QPushButton *m_vorschlag = nullptr;
    QList<Planhinweis> m_eintraege;
};

} // namespace tz

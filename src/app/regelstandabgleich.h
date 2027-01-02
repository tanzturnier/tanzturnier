// Regelwerksstand beim Öffnen einer Veranstaltung: vergleicht über den Kern
// (pruefeRegelstand), fragt nach, hält die Entscheidung im Turnierbericht fest und
// sammelt die Hinweise. Ohne Oberfläche (arc42 8.2a, Regel-Engine-Entwurf 4.4).
#pragma once

#include "kern/regelfassung.h"

#include <QCoreApplication>
#include <QSet>
#include <QStringList>

#include <functional>

namespace tz {

class Regelstandabgleich {
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
public:
    struct Haken {
        std::function<bool(const QString &text)> frage;               // true = beim gespeicherten Stand bleiben
        std::function<void(const QString &text, bool warnung)> melde; // ohne Wahl
    };
    explicit Regelstandabgleich(Haken haken) : m_haken(std::move(haken)) {}

    // true = `v` geändert, muss gespeichert werden.
    bool pruefe(Veranstaltung &v);
    // Alle Hinweise und Fragen des letzten Aufrufs, auch die nicht eigens gemeldeten.
    const QStringList &hinweise() const { return m_hinweise; }

private:
    bool frage(const QString &text);
    void melde(const QString &text, bool warnung);
    void behandle(Veranstaltung &v, const Regelstandabweichung &a);
    void frageGespeicherterStand(Veranstaltung &v, const Regelstandabweichung &a);
    void frageUnlesbarerStand(Veranstaltung &v, const Regelstandabweichung &a);
    void meldeAuffaelligkeiten(const Veranstaltung &v, const QSet<Verband> &behandelt);
    void meldeNichtAngetretene(const Veranstaltung &v);
    void vermerkeEntscheidung(Veranstaltung &v, const Regelstandabweichung &a, bool bleiben, const QString &zusatz);
    void wechsle(Veranstaltung &v, Verband verband);
    QString warnungGewertet() const;

    Haken m_haken;
    QStringList m_hinweise;
    bool m_begonnen = false; // es sind schon Runden gewertet
    bool m_geaendert = false;
};

} // namespace tz

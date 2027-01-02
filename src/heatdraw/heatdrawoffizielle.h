// Einsätze der Offiziellen für HeatDraw (docs/heatdraw.md): wer bei der Veranstaltung dabei ist, seine Aufgabe je
// Turnier und, wo nicht alle dran sind, die Personen einer Runde. Nur Nummern, nie Namen; wer weder WDSF-MIN noch
// DTV-Nummer hat, fehlt. Nur wenn der Anwender es eigens eingeschaltet hat (HeatdrawZuordnung::offizielle).
#pragma once

#include "kern/modell.h"

#include <QJsonArray>
#include <QString>
#include <QStringList>

#include <map>
#include <vector>

namespace tz {

class HeatdrawOffizielle {
public:
    explicit HeatdrawOffizielle(const Veranstaltung &v); // ohne den Schalter bleibt alles leer

    QJsonArray personen() const;                 // der Veranstaltung
    QJsonArray aufgaben(const Turnier &t) const; // `t`: das getanzte Turnier
    // Wer in der Runde im Einsatz ist; leer: alle des Turniers. `runde` -1: noch nicht angelegt.
    QJsonArray inRunde(const Turnier &t, int runde) const;
    QJsonArray beiEhrung(const Turnier &t) const;

private:
    struct Person {
        QString id, min, dtv;
    };
    QString merke(const QString &id, const std::string &min, const std::string &dtv);
    QStringList gericht(const std::vector<int> &ids) const;
    QStringList funktionaere(const std::vector<int> &ids) const;
    QStringList leitung(const Turnier &t) const;

    const Veranstaltung &m_v;
    std::vector<Person> m_personen;
    std::map<int, QString> m_richter, m_funktionaere; // Id im Programm -> Kennung, ohne Nummer leer
};

} // namespace tz

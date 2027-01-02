// Spalten und Blöcke der Zeitachse eines Tages, ohne Oberfläche. Gezeichnet werden sie in zeitachse.h.
#pragma once

#include "achsenblock.h"
#include "zeitplantexte.h"

#include <QHash>

namespace tz {

class Zeitplanachse {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    Zeitplanachse(const Zeitplantexte &texte, const QList<Planhinweis> &hinweise);

    QList<Achsenspalte> spalten() const;
    QList<Achsenblock> bloecke() const;
    // Lage der Jetzt-Linie in Sekunden ab Mitternacht; leer = keine.
    std::optional<int> jetzt(const std::string &uhrzeit) const;

private:
    int ersatzbeginn() const;
    std::optional<Achsenblock> block(const Zeitplanposition &p, int spalte, int laufend) const;
    void setzeZeiten(Achsenblock &b, const Zeitplanposition &p, const Planzeit &t, int laufend) const;
    void setzeWarnungen(Achsenblock &b, QStringList &hilfe) const;
    QString zeittext(const Achsenblock &b, const Planzeit &t) const;
    QString rundentext(const Planzeit &t) const;

    const Zeitplantexte m_t;
    const QList<Planhinweis> m_hinweise;
    QDate m_tag;
    QHash<int, int> m_farben;
};

} // namespace tz

// Große Tabellen füllen, ohne dass die Oberfläche steht.
//
// Bei Spalten mit QHeaderView::ResizeToContents misst Qt nach jeder gesetzten Zelle alle Zeilen neu, der
// Aufwand wächst mit dem Quadrat der Zeilenzahl: 800 Starter hielten das Programm über zehn Sekunden an.
// Dieser Rahmen hält die Spaltenbreiten fest, solange er lebt; danach misst Qt genau einmal.
//
//     const Tabellenaufbau aufbau(m_tabelle);
//     m_tabelle->setRowCount(…);
//     for (…) m_tabelle->setItem(…);
//
// Gehört vor jedes Füllen, dessen Zeilenzahl mit der Veranstaltung wächst (Starter, Meldungen, Turniere).
// Ob das reicht, prüft „tanzturnier --messlauf“.
#pragma once

#include <QHeaderView>
#include <QPointer>
#include <QTableView>

#include <vector>

namespace tz {

class Tabellenaufbau {
public:
    explicit Tabellenaufbau(QTableView *tabelle)
        : m_kopf(tabelle->horizontalHeader())
    {
        for (int i = 0; i < m_kopf->count(); ++i)
            if (m_kopf->sectionResizeMode(i) == QHeaderView::ResizeToContents) {
                m_spalten.push_back(i);
                m_kopf->setSectionResizeMode(i, QHeaderView::Fixed);
            }
    }
    ~Tabellenaufbau()
    {
        if (m_kopf)
            for (int i : m_spalten)
                if (i < m_kopf->count())
                    m_kopf->setSectionResizeMode(i, QHeaderView::ResizeToContents);
    }
    Tabellenaufbau(const Tabellenaufbau &) = delete;
    Tabellenaufbau &operator=(const Tabellenaufbau &) = delete;

private:
    QPointer<QHeaderView> m_kopf;
    std::vector<int> m_spalten;
};

} // namespace tz

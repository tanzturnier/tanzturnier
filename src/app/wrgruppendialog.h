// „Wertungsrichter-Gruppen“ von Hand (Formation, TSO G I 18.1).
#pragma once

#include "ablaufdialog.h"

#include <utility>
#include <vector>

class QLabel;
class QPushButton;

namespace tz {

class WrGruppenDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    WrGruppenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    std::vector<Wrgruppe> gruppen() const;

private:
    void pruefe();

    const Turnier &m_t;
    const Runde &m_runde;
    std::vector<std::pair<int, QComboBox *>> m_felder; // je Wertungsrichter
    QLabel *m_hinweis = nullptr;
    QPushButton *m_ok = nullptr;
};

} // namespace tz

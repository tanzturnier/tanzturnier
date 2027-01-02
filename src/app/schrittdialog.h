// „Schrittbegrenzung“: Vermerk der Kontrollkommission zu einem Paar.
#pragma once

#include "ablaufdialog.h"

namespace tz {

class SchrittDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    SchrittDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    int startnummer() const;
    bool disqualifikation() const;

private:
    QComboBox *m_paar = nullptr, *m_art = nullptr;
};

} // namespace tz

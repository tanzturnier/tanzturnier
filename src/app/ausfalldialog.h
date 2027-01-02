// „Ausfall / Disqualifikation“: wer, ab welchem Tanz, warum.
#pragma once

#include "ablaufdialog.h"

class QCheckBox;
class QDialogButtonBox;
class QLineEdit;

namespace tz {

class AusfallDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    AusfallDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    Rundenausfall ausfall() const;

private:
    void zeigeFreigabe();
    void pruefeUndSchliesse();

    QComboBox *m_paar = nullptr, *m_ab = nullptr, *m_art = nullptr;
    QCheckBox *m_entschuldigt = nullptr;
    QLineEdit *m_grund = nullptr;
    QDialogButtonBox *m_knoepfe = nullptr;
    int m_danach = 0; // Zeile „nach der Runde“
};

} // namespace tz

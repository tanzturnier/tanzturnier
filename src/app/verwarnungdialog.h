// „Verwarnung“ durch die Turnierleitung; zeigt, wer schon verwarnt ist.
#pragma once

#include "ablaufdialog.h"

class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

class VerwarnungDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    VerwarnungDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    Verwarnung verwarnung() const;

private:
    QStringList frueher(int startnummer) const; // „Runde: Grund“
    void zeige();

    const Turnier &m_t;
    QComboBox *m_wer = nullptr;
    QLineEdit *m_grund = nullptr;
    QLabel *m_hinweis = nullptr;
    QPushButton *m_ok = nullptr;
};

} // namespace tz

// „Paar zieht zurück“: wer, und ob jemand nachrückt.
#pragma once

#include "ablaufdialog.h"

#include <vector>

class QCheckBox;

namespace tz {

class RueckzugDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // `nachruecken`: Beschriftung des Menüpunkts, auf den der Hinweis bei mehreren Kandidaten verweist.
    RueckzugDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, const QString &nachruecken, QWidget *eltern);
    int startnummer() const; // 0 = keine gewählt
    bool entschuldigt() const;
    int nachruecker() const; // 0 = niemand

private:
    void fuellePaare(const Turnier &t, const Runde &r);
    void beschrifteNachruecker(const Turnier &t);

    const std::vector<int> m_kandidaten;
    const bool m_ruecktNach;
    QComboBox *m_paar = nullptr;
    QCheckBox *m_entschuldigt = nullptr, *m_nach = nullptr;
};

} // namespace tz

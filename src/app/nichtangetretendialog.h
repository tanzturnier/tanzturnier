// „Nicht angetreten“: nach der Runde ankreuzen, wer nicht getanzt hat.
#pragma once

#include "ablaufdialog.h"

#include <vector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class QVBoxLayout;

namespace tz {

class NichtAngetretenDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    NichtAngetretenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    std::vector<int> gewaehlt() const;
    bool entschuldigt() const;
    QStringList neuMitKreuzen() const; // neu Gewählte, für die Kreuze vorliegen

private:
    void baueListe(const Turnier &t);
    void fuelleZeile(const Turnier &t, int z);
    void baueKnoepfe(QVBoxLayout *l);
    void filtere();
    void zeigeStand();
    void waehleNummer();

    const Runde &m_runde;
    const bool m_liegtVor;
    const std::vector<int> m_verdacht; // ohne jedes Kreuz
    std::vector<int> m_summen;         // wie abgegeben, auch für schon ausgetragene Paare
    QTableWidget *m_liste = nullptr;
    QLineEdit *m_nummer = nullptr;
    QCheckBox *m_nur = nullptr, *m_entschuldigt = nullptr;
    QLabel *m_stand = nullptr;
};

} // namespace tz

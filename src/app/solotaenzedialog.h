// „Solotänze“: welche Tänze im Finale solo getanzt werden, bei Grand Slams nach der Folge des Ortes.
#pragma once

#include "ablaufdialog.h"

#include "kern/solofinale.h"

#include <string>
#include <vector>

class QCheckBox;
class QVBoxLayout;

namespace tz {

class SolotaenzeDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    SolotaenzeDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    const Solofolge *folge() const; // die des gewählten Ortes; nullptr = eigene Auswahl
    std::vector<std::string> solotaenze() const;
    bool unveraendert(const Turnier &t, const Runde &r) const; // die Wahl entspricht schon der Runde

private:
    void baueOrte(QVBoxLayout *l);
    void waehleOrt(const Runde &r);

    const std::vector<Solofolge> m_folgen;
    const std::vector<std::string> m_taenze;
    QComboBox *m_ort = nullptr; // nur wenn es Folgen je Ort gibt
    std::vector<QCheckBox *> m_kaesten;
};

} // namespace tz

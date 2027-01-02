// „Kreuze umsetzen“ (WDSF): Kreuze für Paare, die nicht getanzt haben, bekommt ein anderes Paar.
#pragma once

#include "ablaufdialog.h"

#include "kern/eingabemaske.h"

#include <map>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

class KreuzeUmsetzenDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    KreuzeUmsetzenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    std::map<int, std::vector<Kreuztausch>> tausch() const; // je Wertungsrichter
    QString angeordnetVon() const;

private:
    struct Zeile {
        int wrId, tanz, von;
        QComboBox *wahl;
    };
    QWidget *baueZeilen(const Turnier &t, const Runde &r);
    void pruefe();

    std::vector<Zeile> m_zeilen;
    QLineEdit *m_von = nullptr;
    QLabel *m_doppelt = nullptr;
    QPushButton *m_ok = nullptr;
};

} // namespace tz

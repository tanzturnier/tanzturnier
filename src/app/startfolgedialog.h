// „Startfolge festlegen“ von Hand: für eine Runde mit Einzelvorträgen oder für jeden Solotanz eines Finales.
#pragma once

#include "ablaufdialog.h"

#include <initializer_list>
#include <vector>

class QHBoxLayout;
class QListWidget;
class QPushButton;
class QVBoxLayout;

namespace tz {

class StartfolgeDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    StartfolgeDialog(Ablaufzugriff zugriff, const Turnier &t, int rundeIndex, QWidget *eltern);
    std::vector<int> folge() const;

private:
    void fuelle(const std::vector<int> &folge);

    const Turnier &m_t;
    QListWidget *m_liste = nullptr;
};

class SolofolgenDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    SolofolgenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern);
    std::vector<std::vector<int>> folgen() const; // je Solotanz

private:
    QWidget *baueTanz(const Turnier &t, const Runde &r, int tanz);

    std::vector<QListWidget *> m_listen;
};

} // namespace tz

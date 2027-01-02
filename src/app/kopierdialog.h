// „Zuteilung kopieren“ und „Turnierleitung kopieren“: Auswahl der Aufgaben und der Zielturniere (Inhalt: turnierkopie.h).
#pragma once

#include "turnierkopie.h"

#include <QDialog>

#include <utility>
#include <vector>

class QCheckBox;
class QListWidget;
class QVBoxLayout;

namespace tz {

class Kopierdialog : public QDialog {
    Q_OBJECT
public:
    Kopierdialog(const Turnierkopie &inhalt, bool leitung, QWidget *eltern);

    std::vector<int> ziele() const;        // Turnier-IDs
    std::vector<Planrolle> rollen() const; // mitzukopierende Aufgaben

private:
    void baueRollen(const Turnierkopie &inhalt, QVBoxLayout *l);
    void baueZiele(const Turnierkopie &inhalt, QVBoxLayout *l);

    bool m_leitung;
    std::vector<Planrolle> m_besetzt;
    std::vector<std::pair<Planrolle, QCheckBox *>> m_haken; // nur „Turnierleitung kopieren“
    QListWidget *m_liste = nullptr;
    QCheckBox *m_mit = nullptr; // nur „Zuteilung kopieren“
};

} // namespace tz

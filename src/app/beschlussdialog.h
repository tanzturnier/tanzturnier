// „Aufstieg durch Beschluss“: ankreuzen, wer aufsteigt.
#pragma once

#include "ablaufdialog.h"

#include "kern/auswertung.h"
#include "kern/beschluss.h"

#include <utility>
#include <vector>

class QLineEdit;
class QListWidget;
class QListWidgetItem;

namespace tz {

// Ist für die Startnummer schon ein Aufstieg durch Beschluss erfasst?
bool beschlussErfasst(const Turnier &t, int startnummer);

class BeschlussDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    struct Stand {
        Beschlussrahmen rahmen;
        Gesamtergebnis ergebnis;
        Beschlussangaben angaben;
        std::vector<int> nummern;
    };
    BeschlussDialog(Ablaufzugriff zugriff, const Turnier &t, const Stand &stand, const QString &titel, QWidget *eltern);
    std::vector<std::pair<int, bool>> wahl() const; // Startnummer, angekreuzt
    QString bemerkung() const;

private:
    QString zeile(const Turnier &t, const Stand &stand, int startnummer) const;

    QListWidget *m_liste = nullptr;
    QLineEdit *m_bemerkung = nullptr;
};

} // namespace tz

// Fenster „Regeln im Zeitplan“: jede geprüfte Regel mit Ergebnis und Befunden; bleibt neben dem Plan offen.
#pragma once

#include "zeitplanstand.h"

#include <QDialog>

#include <functional>
#include <vector>

class QLabel;
class QTreeWidget;

namespace tz {

// Ohne Q_OBJECT, mit den Übersetzungen der Seite „Zeitplan“.
class Regelfenster : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    // `zeigeBlock`: eine Zeile mit Block wurde angeklickt
    Regelfenster(QWidget *eltern, std::function<void(int positionId)> zeigeBlock);

    void fuelle(const Zeitplanstand &stand, const std::vector<Regelergebnis> &pruefung);
    QTreeWidget *liste() const { return m_liste; }

private:
    const std::function<void(int)> m_zeigeBlock;
    QLabel *m_stand = nullptr;
    QTreeWidget *m_liste = nullptr;
};

} // namespace tz

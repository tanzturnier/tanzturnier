// „Startnummern vergeben“: alle gemeldeten Starter nach der gewählten Reichweite
// (einheitlich, je Turnier, je Turniertag) neu nummerieren. Auf Wunsch bekommen
// zuerst die Starter der WDSF-Turniere die Nummern 10 bis 999. Der Dialog zeigt
// das Ergebnis vorab; vergeben wird erst danach (VeranstaltungSeite::vergebeNummern).
#pragma once

#include "kern/modell.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace tz {

class StartnummernvergabeDialog : public QDialog {
    Q_OBJECT
public:
    explicit StartnummernvergabeDialog(const Veranstaltung &v, QWidget *eltern = nullptr);
    bool wdsfZuerst() const;
    int uebrigeAb() const;
    // Für den Selbsttest
    QCheckBox *wdsfWahl() const { return m_wdsf; }
    QSpinBox *uebrigeFeld() const { return m_ab; }
    QLabel *vorschau() const { return m_vorschau; }
    QPushButton *vergebenKnopf() const { return m_vergeben; }

private:
    void aktualisiere();
    Veranstaltung m_probe; // nur, was die Vergabe braucht
    QCheckBox *m_wdsf;
    QSpinBox *m_ab;
    QLabel *m_vorschau;
    QPushButton *m_vergeben;
};

} // namespace tz

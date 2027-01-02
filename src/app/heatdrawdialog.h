// „HeatDraw“ im Menü Datei: Schalter der Veranstaltung, Verbindungsprüfung, letzter Versand und letzter Fehler.
#pragma once

#include <QDialog>

class QCheckBox;
class QLabel;
class QPushButton;

namespace tz {

class HeatdrawAusgabe;

class HeatdrawDialog : public QDialog {
    Q_OBJECT
public:
    explicit HeatdrawDialog(HeatdrawAusgabe &ausgabe, QWidget *eltern = nullptr);
    void accept() override;

    // Für Tests
    QCheckBox *schalter() const { return m_an; }
    QCheckBox *test() const { return m_test; }
    QCheckBox *offizielle() const { return m_offizielle; }
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QLabel *meldung() const { return m_meldung; }
    QLabel *stand() const { return m_stand; }

private:
    void zeigeStand();

    HeatdrawAusgabe &m_ausgabe;
    QCheckBox *m_an, *m_test, *m_offizielle;
    QPushButton *m_pruefen;
    QLabel *m_meldung, *m_stand;
};

} // namespace tz

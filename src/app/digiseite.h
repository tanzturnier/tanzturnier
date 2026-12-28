#pragma once
#include "seiten.h"
#include "server/checkinterminal.h"

class QCheckBox;
class QSpinBox;
class QComboBox;
class QTimer;

namespace tz {
// Dialog „Tablet der Turnierleitung“ (Kopplungscode, gekoppelte Geräte) öffnen;
// nicht modal, schließt sich selbst. Aufruf aus dem Reiter „Digis“ und aus der
// Ecke des Turnierfensters (B6).
void zeigeTabletDialog(Webserver &server, QWidget *eltern);
// Self-Service-Terminals des Check-ins koppeln und einstellen (docs/checkin-terminal.md).
void zeigeTerminalDialog(Webserver &server, QWidget *eltern);
Terminaleinstellung ladeTerminaleinstellung();
void speichereTerminaleinstellung(const Terminaleinstellung &e);

class DigiSeite : public Seite {
    Q_OBJECT
public:
    DigiSeite(Kontext &k, int id);
    void zeige(int turnier) override;
signals:
    void zumAblauf();
private:
    void aktualisiere();
    void pruefeAutomatischeWeiterleitung();
    void hideEvent(QHideEvent *e) override;
    void druckeBoegen();
    void stelleBrowserUm(bool an);
    void zeigeBrowserweg();
    int m_id;
    QLabel *m_titel, *m_qr, *m_info, *m_hinweis;
    QTableWidget *m_liste, *m_vorschau;
    QLabel *m_stand;
    QComboBox *m_adresse;
    // Absolut gewertete Runden (AJS) werden je Tanz freigegeben: Auswahl des Tanzes, dessen
    // Stand, Bogen und Korrektur die Seite zeigt. Folgt dem zuletzt freigegebenen Tanz, bis
    // jemand von Hand wählt. -1 = ganze Runde (Kreuze, Plätze).
    QComboBox *m_tanz;
    QLabel *m_tanzText;
    bool m_tanzVonHand = false;
    int gewaehlterTanz() const;
    // Countdown auf den Geräten (nur AJS): Start mit der Musik, Vorgabe nach WDSF je Runde und Tanz.
    QWidget *m_uhrZeile;
    QSpinBox *m_uhrDauer;
    QPushButton *m_uhrKnopf;
    QLabel *m_uhrRest;
    std::pair<int, int> m_uhrFuer{-1, -1};
    QCheckBox *m_pins;
    QCheckBox *m_autoWeiter;
    QCheckBox *m_browser; // gilt für den ganzen Rechner, nicht nur für dieses Turnier
    QPushButton *m_pinFrei, *m_frei, *m_korrektur;
    QTimer *m_takt;
};
}

#pragma once
#include "seiten.h"
#include "server/checkinterminal.h"

class QCheckBox;
class QSpinBox;
class QComboBox;
class QTimer;
class QDialog;
class QVBoxLayout;

namespace tz {
struct DigiBogen;
struct DigiWertungsbogen;
struct Digizeile;
class Digistand;
// Dialog „Tablet der Turnierleitung“ (Kopplungscode, gekoppelte Geräte) öffnen;
// nicht modal, schließt sich selbst. Aufruf aus „Digis einrichten …“ des
// Turnierfensters (B6).
void zeigeTabletDialog(Webserver &server, QWidget *eltern);
// Self-Service-Terminals des Check-ins koppeln und einstellen (docs/checkin-terminal.md).
void zeigeTerminalDialog(Webserver &server, QWidget *eltern);
Terminaleinstellung ladeTerminaleinstellung();
void speichereTerminaleinstellung(const Terminaleinstellung &e);
// Anwesenheit vom Tablet der Turnierleitung setzen; Vorgabe aus.
bool ladeTabletAnwesenheit();
void speichereTabletAnwesenheit(bool an);

// Digitale Wertung der laufenden Runde: Stand je Wertungsrichter, Bogen, Tanzfreigabe, Countdown, Korrektur. Steht im
// Schritt „Wertungen erfassen“ der AblaufSeite. Was für das ganze Turnier gilt (PINs, Zugang, Geräte), liegt im
// Dialog „Digis einrichten“, den das Turnierfenster öffnet.
// Darf im Browser gewertet werden? Unverschlüsselt, deshalb nur, wenn es jemand eingeschaltet hat (P1-7, 2026-12-30).
bool browserwertungErlaubt();

class DigiSeite : public Seite {
    Q_OBJECT
public:
    DigiSeite(Kontext &k, int id);
    void zeige(int turnier) override;
    void zeigeEinrichtung(int turnier);
    QDialog *einrichtung() const { return m_einrichtung; }
    bool imEinsatz() const;    // PINs frei oder schon ein Bogen dieser Runde da
    QString kurzstand() const; // „3 von 5 Bögen“; leer ohne offene Runde
    QStringList leereAkkus() const; // angemeldete Wertungsrichter des Turniers mit fast leerem Akku
signals:
    void standGeaendert();
    void weitergegangen(); // nach vollständiger Abgabe selbst zur Auswertung
private:
    // Aufbau
    void baueKopf(QVBoxLayout *l);
    void baueListe();
    void baueTanzwahl(QVBoxLayout *bogen);
    void baueUhr(QVBoxLayout *bogen);
    void baueBogen(QVBoxLayout *bogen);
    void baueKnoepfe(QVBoxLayout *l);
    void verbindeBedienung();
    void verbindeDienst();
    void baueZugangsangaben(QVBoxLayout *info);
    void baueZugangsliste();
    void baueEinrichtungsknoepfe(QVBoxLayout *l);
    // Anzeige; gerechnet wird in digistand.h
    void aktualisiere();
    void zeigeTanzwahl(const Digistand &stand);
    QList<Digizeile> zeigeGeraete(const Digistand &stand);
    void setzeZeile(int z, const Digizeile &w, const QString &pin);
    void zeigeUhr(const Digistand &stand);
    void zeigeBogen(const Digistand &stand, const DigiBogen *bogen);
    void zeigeFreigabe(const Digistand &stand, int erfasst);
    void gibBogenErneutFrei();
    void druckePinListe();
    void pruefeAutomatischeWeiterleitung();
    void showEvent(QShowEvent *e) override;
    void baueEinrichtung();
    bool sichtbar() const;
    const Turnier *meinTurnier() const;
    DigiWertungsbogen druckbogen(const Turnier &t, int ri, int wertungsrichter) const;
    QList<DigiWertungsbogen> boegen(int ri) const;
    void druckeBoegen(bool alleRunden);
    void stelleBrowserUm(bool an);
    void zeigeBrowserweg();
    int m_id;
    QDialog *m_einrichtung;
    QLabel *m_zugangStand; // Grund wie m_hinweis, im Dialog
    QTableWidget *m_zugang; // Wertungsrichter, PIN, Verbindung, Akku
    QLabel *m_qr, *m_info, *m_hinweis;
    QTableWidget *m_liste, *m_vorschau;
    QLabel *m_akkuwarnung = nullptr, *m_stand;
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

// Dialog „WDSF: Bestand und Lizenzen …“ im Menü „Turnier“: lädt den Bestand
// der WDSF (alle aktiven Personen mit Lizenzen, alle aktiven Paare) auf den
// Rechner, prüft die Starter und Offiziellen der WDSF-Turniere dagegen (ohne
// Internet) oder einzeln online, und sucht im Bestand. Nur lesend.
#pragma once

#include "wdsf/wdsfbestand.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTableWidget;

namespace tz {

class WdsfLizenzDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur. `datei` leer = Ablage des Programms.
    WdsfLizenzDialog(const QString &token, const Veranstaltung &v, QWidget *eltern = nullptr, const QString &datei = {});

    // Nach accept(): die Prüfung, deren Vorschläge eingetragen werden sollen.
    const WdsfLizenzpruefung &pruefung() const { return m_pruefung; }

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    WdsfClient &client() { return m_client; }
    const WdsfBestand &bestand() const { return m_bestand; }
    QPushButton *ladeKnopf() const { return m_laden; }
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QPushButton *eintragKnopf() const { return m_eintragen; }
    QRadioButton *onlineWahl() const { return m_online; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QTableWidget *treffer() const { return m_treffer; }
    QLineEdit *suchfeld() const { return m_suche; }
    QLabel *bestandZeile() const { return m_stand; }
    QLabel *uebersicht() const { return m_uebersicht; }
    bool beschaeftigt() const { return m_laedt; }

private:
    void zeigeStand();
    void ladeBestand();
    void pruefe();
    void fuelle();
    void suche();
    void zeige(const QString &text, bool fehler = false);
    void stelleKnoepfe();

    const Veranstaltung &m_v;
    QString m_datei;
    WdsfClient m_client;
    WdsfBestand m_bestand;
    WdsfLizenzpruefung m_pruefung;
    bool m_laedt = false;

    QLabel *m_stand, *m_uebersicht, *m_meldung;
    QPushButton *m_laden, *m_pruefen, *m_eintragen;
    QRadioButton *m_offline, *m_online;
    QCheckBox *m_nurAuffaellige;
    QTableWidget *m_tabelle, *m_treffer;
    QLineEdit *m_suche;
};

// Bei WDSF-Turnieren braucht der DJ eine WDSF-Lizenz. Warnt zu jeder neu gewählten Person ohne MIN und,
// wenn ein gültiger Bestand auf dem Rechner liegt (`datei` leer = Ablage des Programms), ohne Lizenz als DJ.
void warneDjLizenz(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Rollen &vorher, const QString &datei = {});

} // namespace tz

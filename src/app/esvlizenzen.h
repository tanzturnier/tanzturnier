// Dialog „Lizenzen und Stammdaten aus der ESV …“ der Seiten Wertungsrichter
// und Turnierleitung: fragt zu jeder Person mit DTV-ID den Lizenzträger bei
// der ESV ab (docs/schnittstelle-esv.md Abschnitt 9.8), zeigt Name, Verein und
// Lizenzen und übernimmt auf Wunsch die Stammdaten. Nur lesend.
//
// Ob eine Lizenz für ein Turnier ausreicht, beurteilt der Dialog nicht; er
// zeigt, was die ESV führt, und hebt Personen ohne Lizenz hervor.
#pragma once

#include "esv/esvclient.h"
#include "kern/modell.h"

#include <QDialog>

class QLabel;
class QPushButton;
class QTableWidget;

namespace tz {

class EsvLizenzDialog : public QDialog {
    Q_OBJECT
public:
    EsvLizenzDialog(Veranstaltung &v, QWidget *eltern = nullptr);

    bool geaendert() const { return m_geaendert; } // Stammdaten wurden übernommen

    // Für den Selbsttest
    QTableWidget *tabelle() const { return m_tabelle; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QLabel *meldung() const { return m_meldung; }
    bool laeuft() const { return m_offen > 0; }

    void reject() override;

private:
    struct Zeile {
        bool richter = false;
        int id = 0; // der Person in der Veranstaltung
        bool gefunden = false;
        EsvLizenztraeger daten;
    };
    void fuelle();
    void rufeAb();
    void uebernimm();
    void setzeStand(int zeile, const QString &text, bool fehler);
    void aktualisiere();

    Veranstaltung &m_v;
    EsvClient m_client;
    QList<Zeile> m_zeilen;
    int m_offen = 0, m_lauf = 0, m_jahr = 0;
    bool m_geaendert = false;
    QTableWidget *m_tabelle;
    QPushButton *m_abrufen, *m_uebernehmen;
    QLabel *m_meldung;
};

} // namespace tz

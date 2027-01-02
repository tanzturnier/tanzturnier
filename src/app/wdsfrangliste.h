// Dialog „WDSF: Weltrangliste und Sternpaare …“ im Menü „Turnier“: holt die
// Weltrangliste zum Turnier, stellt sie den gemeldeten Paaren gegenüber,
// schlägt die Freilose („Sternpaare“) vor und trägt Plätze und Freilose auf
// Knopfdruck ins Turnier ein (docs/schnittstelle-wdsf.md Abschnitt 7). Nur lesend.
#pragma once

#include "wdsf/wdsfimport.h"

#include <QDialog>

class QCheckBox;
class QDateEdit;
class QLabel;
class QPushButton;
class QTableWidget;

namespace tz {

class WdsfRanglisteDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur.
    WdsfRanglisteDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern = nullptr);

    // Nach accept(): Vorschlag mit der Zuordnung, die angekreuzten Starter, Stand der Rangliste.
    const WdsfSternvorschlag &vorschlag() const { return m_vorschlag; }
    QSet<int> gesetzt() const;
    QDate stand() const { return m_geladenerStand; }

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    WdsfClient &client() { return m_client; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QCheckBox *nurGemeldeteWahl() const { return m_nurGemeldete; }
    QLabel *meldung() const { return m_meldung; }
    QLabel *uebersicht() const { return m_uebersicht; }

private:
    const Turnier *turnier() const;
    void rufeAb();
    void fuelle();
    void fuelleZeile(int i, bool begonnen, bool vergeben);
    void zaehle();
    void zeige(const QString &text, bool fehler = false);

    const Veranstaltung &m_v;
    int m_turnierId;
    WdsfClient m_client;
    WdsfRanglistenFilter m_filter;
    WdsfSternvorschlag m_vorschlag;
    QDate m_geladenerStand;
    bool m_laedt = false, m_geladen = false;
    int m_lauf = 0;

    QDateEdit *m_stand;
    QPushButton *m_abrufen, *m_uebernehmen;
    QCheckBox *m_nurGemeldete;
    QTableWidget *m_tabelle;
    QLabel *m_uebersicht, *m_meldung;
};

} // namespace tz

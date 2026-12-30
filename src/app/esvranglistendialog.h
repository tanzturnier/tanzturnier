// Dialog „ESV: Rangliste und Sternchenpaare …“ im Menü „Turnier“: holt die DTV-Rangliste zum Turnier, schlägt die
// Sterne nach TSO F I 4.2.4 vor und trägt sie auf Knopfdruck ein (docs/schnittstelle-esv.md). Nur lesend.
#pragma once

#include "esv/esvclient.h"
#include "esv/esvrangliste.h"

#include <QDialog>

class QDateEdit;
class QLabel;
class QPushButton;
class QTableWidget;

namespace tz {

class EsvRanglisteDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur.
    EsvRanglisteDialog(const Veranstaltung &v, int turnierId, QWidget *eltern = nullptr);

    // Nach accept(): Starter-ID → Sterne, wie in der Tabelle gewählt.
    QHash<int, int> sterne() const;
    const EsvRangliste &rangliste() const { return m_liste; }
    const EsvSternvorschlag &vorschlag() const { return m_vorschlag; }

    // Für Tests
    QTableWidget *tabelle() const { return m_tabelle; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QLabel *meldung() const { return m_meldung; }
    QLabel *uebersicht() const { return m_uebersicht; }
    bool laedt() const { return m_laedt; }

private:
    const Turnier *turnier() const;
    void rufeAb();
    void fuelle();
    void zaehle();

    const Veranstaltung &m_v;
    int m_turnierId;
    EsvClient m_client;
    QString m_id;
    EsvRangliste m_liste;
    EsvSternvorschlag m_vorschlag;
    bool m_laedt = false;

    QDateEdit *m_stand;
    QPushButton *m_abrufen, *m_uebernehmen;
    QTableWidget *m_tabelle;
    QLabel *m_uebersicht, *m_meldung;
};

} // namespace tz

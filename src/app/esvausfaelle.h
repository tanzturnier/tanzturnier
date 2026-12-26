// Dialog „Ausgefallene Turniere an die ESV melden“ (docs/anforderungen-dtv.md 1.8):
// alle noch nicht gemeldeten Ausfälle der Veranstaltung, nach Tagen geordnet, in
// einem Schritt senden. Jedes Turnier geht als eigene Meldung hinaus.
#pragma once

#include "esv/esvclient.h"
#include "kern/modell.h"

#include <QDialog>

class QLabel;
class QListWidget;
class QPushButton;

namespace tz {

class EsvAusfallDialog : public QDialog {
    Q_OBJECT
public:
    explicit EsvAusfallDialog(Veranstaltung &v, QWidget *eltern = nullptr);

    bool geaendert() const { return m_geaendert; } // mindestens eine Meldung wurde angenommen
    void reject() override;

    // Für den Selbsttest
    QListWidget *liste() const { return m_liste; }
    QPushButton *sendeKnopf() const { return m_senden; }
    QLabel *meldung() const { return m_meldung; }
    bool laeuft() const { return m_laeuft; }

private:
    void sende();
    void naechstes();
    void aktualisiere();
    Turnier *turnier(int id);

    Veranstaltung &m_v;
    EsvClient m_client;
    QList<int> m_offen; // Turnier-IDs des laufenden Versands
    int m_gemeldet = 0;
    bool m_laeuft = false, m_geaendert = false;
    QStringList m_fehler;
    QListWidget *m_liste;
    QPushButton *m_senden;
    QLabel *m_meldung;
};

} // namespace tz

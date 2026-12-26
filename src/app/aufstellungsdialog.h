// Dialog „Aufstellungen …“: wer aus einer Formation oder Gruppe in der
// anstehenden Runde tanzt (docs/anforderungen-dtv.md 2.10 bis 2.10.2). Links die
// Teams mit ihrem Prüfergebnis, rechts die Aktiven in der Reihenfolge des
// Formblatts. Namen und Nummern sind nicht änderbar, nur die Aufstellung.
#pragma once

#include "kern/modell.h"

#include <QDialog>

class QLabel;
class QListWidget;

namespace tz {

class AufstellungsDialog : public QDialog {
    Q_OBJECT
public:
    AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern = nullptr);

    // Geänderte Aufstellungen: Starter-ID → Schlüssel der Startenden
    const std::vector<Rundenaufstellung> &geaendert() const { return m_geaendert; }

    // Für den Selbsttest
    QListWidget *teams() const { return m_teams; }
    QListWidget *aktive() const { return m_aktive; }
    QLabel *befund() const { return m_befund; }

private:
    void zeigeTeam();
    void uebernimm();
    std::vector<std::string> stand(int starterId) const;
    void pruefeTeam(int zeile);

    Veranstaltung m_v; // Arbeitskopie
    int m_turnier, m_runde;
    bool m_fuellt = false;
    std::vector<Rundenaufstellung> m_geaendert;
    QListWidget *m_teams, *m_aktive;
    QLabel *m_befund;
};

} // namespace tz

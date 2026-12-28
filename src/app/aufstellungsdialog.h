// Dialog „Aufstellungen …“: wer aus einer Formation oder Gruppe in der
// anstehenden Runde tanzt (docs/anforderungen-dtv.md 2.10 bis 2.10.2). Links die
// Teams mit ihrem Prüfergebnis, rechts die Aktiven in der Reihenfolge des
// Formblatts. Namen und Nummern aus der ESV sind nicht änderbar, nur die
// Aufstellung. Bei allen anderen Teams lassen sich Aktive eintragen, ändern und
// entfernen (kern/aufstellung.h, aktiveBearbeitbar).
#pragma once

#include "kern/aufstellung.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace tz {

class AufstellungsDialog : public QDialog {
    Q_OBJECT
public:
    AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern = nullptr);

    // Geänderte Aufstellungen je Runde und Team, in der Folge der ersten Änderung; anwenden mit berichtigeStartende
    struct Aenderung {
        int runde = 0, starterId = 0;
        std::vector<std::string> aktive;
    };
    const std::vector<Aenderung> &geaendert() const { return m_geaendert; }

    // Eingetragene, geänderte und entfernte Aktive in dieser Folge; vor `geaendert` anwenden (aendereAktive)
    const std::vector<Aktivenaenderung> &stammaenderungen() const { return m_stamm; }

    // Wendet eine Änderung auf das gewählte Team an; leer = angenommen, sonst der Grund.
    QString aendere(const std::string &alt, const std::optional<Aktiver> &neu);
    void kreuzeAlleAn();

    // Für den Selbsttest
    QComboBox *rundenwahl() const { return m_rundenwahl; }
    QListWidget *teams() const { return m_teams; }
    QListWidget *aktive() const { return m_aktive; }
    QLabel *befund() const { return m_befund; }

private:
    void zeigeRunde();
    void zeigeTeam();
    void uebernimm();
    void bearbeite(bool neu);
    void entferne();
    void setzeKnoepfe();
    const Starter *gewaehlt() const;
    std::vector<std::string> stand(int starterId) const;
    void pruefeTeam(int zeile);

    Veranstaltung m_v; // Arbeitskopie
    int m_turnier, m_runde;
    bool m_fuellt = false;
    std::vector<Aenderung> m_geaendert;
    QComboBox *m_rundenwahl = nullptr; // nur, wenn es mehrere Runden gibt
    std::vector<Aktivenaenderung> m_stamm;
    QListWidget *m_teams, *m_aktive;
    QPushButton *m_neu, *m_bearbeiten, *m_entfernen, *m_alle;
    QLabel *m_befund;
};

} // namespace tz

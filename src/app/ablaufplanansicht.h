// Ablaufplan-Ansicht (2026-12-21): zeichnet den Rundenablauf einer
// Wettbewerbsart aus den Regeldaten (kern/ablaufplan.h). Zwei Einstiege:
// Veranstaltungsseite (Regelwerk: Fassung, Art und Ablauf wählbar) und
// Ablaufseite des Turniers (dessen eigener Ablauf). Drucken nur über die
// Vorschau (zeigeVorschau), in der eingestellten Drucksprache.
#pragma once

#include "kern/ablaufplan.h"
#include "kern/stammdaten.h"

#include <QDialog>

#include <optional>

class QComboBox;
class QLabel;
class QGraphicsScene;

namespace tz {

class PlanSicht;

class AblaufplanAnsicht : public QDialog {
    Q_OBJECT
public:
    // Regelwerksansicht: Fassung (Verband/Kennung) vorgewählt, Art/Ablauf wählbar.
    AblaufplanAnsicht(const std::string &verband, const std::string &fassung, QWidget *eltern = nullptr);
    // Ablauf eines Turniers (Kopie der Veranstaltung: die Ansicht ist nicht modal).
    AblaufplanAnsicht(const Veranstaltung &v, int turnierIndex, QWidget *eltern = nullptr);

    const Ablaufplan &plan() const { return m_plan; }
    QComboBox *fassungsauswahl() const { return m_fassung; }
    QComboBox *artauswahl() const { return m_art; }
    // Selbsttest: Zoom und Drucken ohne Maus.
    void vergroessern();
    void verkleinern();
    void einpassen();
    void drucken();
    double zoom() const;

private:
    void baue(bool mitAuswahl);
    void fuelleFassungen(const std::string &verband, const std::string &fassung);
    void fuelleArten();
    void zeigePlan();
    const Regelwerk *gewaehltesRegelwerk() const;

    std::optional<Veranstaltung> m_v;
    int m_turnier = -1;
    Ablaufplan m_plan;
    QComboBox *m_fassung = nullptr;
    QComboBox *m_art = nullptr;
    QLabel *m_kopf = nullptr;
    QLabel *m_sperre = nullptr;
    QGraphicsScene *m_szene = nullptr;
    PlanSicht *m_sicht = nullptr;
};

} // namespace tz

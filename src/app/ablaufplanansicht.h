// Ablaufplan-Ansicht (2026-12-21): zeichnet den Rundenablauf einer
// Wettbewerbsart aus den Regeldaten (kern/ablaufplan.h). Zwei Einstiege:
// Veranstaltungsseite (Regelwerk: Fassung, Art und Ablauf wählbar) und
// Ablaufseite des Turniers (dessen eigener Ablauf). Die Regelwerksansicht beginnt
// mit der Übersicht aller Abläufe aller Fassungen (Runden, zulässige Wertungen). Drucken nur über die
// Vorschau (zeigeVorschau), in der eingestellten Drucksprache.
#pragma once

#include "kern/ablaufplan.h"
#include "kern/stammdaten.h"

#include <QDialog>

#include <optional>

class QComboBox;
class QLabel;
class QGraphicsScene;
class QTabWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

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
    QTreeWidget *uebersicht() const { return m_uebersicht; }
    // Plan zu einer Zeile der Übersicht (Ablauf oder eine seiner Runden) öffnen.
    void oeffnePlan(QTreeWidgetItem *zeile);
    // Selbsttest: Zoom und Drucken ohne Maus.
    void vergroessern();
    void verkleinern();
    void einpassen();
    void drucken();
    double zoom() const;

private:
    void baue(bool mitAuswahl);
    QVBoxLayout *baueAuswahl(QVBoxLayout *aussen); // Reiter mit Übersicht; liefert den Platz für den Plan
    void baueFuss(QVBoxLayout *l, QVBoxLayout *aussen); // `aussen`: eigene Zeile für „Schließen“, nullptr = bei den übrigen
    void fuelleFassungen(const std::string &verband, const std::string &fassung);
    void fuelleArten();
    void fuelleUebersicht();
    static void fuelleAblauf(QTreeWidgetItem *kopf, const std::vector<Ablaufuebersicht> &alle, const Ablaufuebersicht &a, const QStringList &fassung);
    void zeigePlan();
    const Regelwerk *gewaehltesRegelwerk() const;

    std::optional<Veranstaltung> m_v;
    int m_turnier = -1;
    Ablaufplan m_plan;
    QComboBox *m_fassung = nullptr;
    QComboBox *m_art = nullptr;
    QTabWidget *m_reiter = nullptr;
    QTreeWidget *m_uebersicht = nullptr;
    QLabel *m_kopf = nullptr;
    QLabel *m_sperre = nullptr;
    QGraphicsScene *m_szene = nullptr;
    PlanSicht *m_sicht = nullptr;
};

} // namespace tz

// Fenster „Veranstaltung prüfen“ (docs/veranstaltung-pruefen.md): Befunde aus
// kern/veranstaltungspruefung.h, nach Turnier gruppiert, und darunter, was geprüft
// wurde. Eine Zeile anklicken springt zur Stelle. Das Fenster bleibt dabei offen und
// prüft nach jeder Änderung neu. Es liest nur.
#pragma once

#include "kern/veranstaltungspruefung.h"

#include <QDialog>
#include <QTimer>

class QCheckBox;
class QLabel;
class QTreeWidget;
class QTreeWidgetItem;

namespace tz {

class Pruefungsfenster : public QDialog {
    Q_OBJECT
public:
    // `v` muss das Fenster überleben.
    explicit Pruefungsfenster(const Veranstaltung &v, QWidget *eltern = nullptr);
    void pruefe();     // sofort
    void nachziehen(); // Veranstaltung geändert: gesammelt, nur wenn sichtbar

    // Für den Selbsttest.
    const Veranstaltungspruefung &ergebnis() const { return m_ergebnis; }
    QTreeWidget *befunde() const { return m_befunde; }
    QTreeWidget *umfang() const { return m_umfang; }
    QLabel *stand() const { return m_stand; }
    QCheckBox *mitHinweisen() const { return m_mitHinweisen; }

signals:
    void sprung(const tz::Veranstaltungsbefund &b);

private:
    void zeige();
    void fuelleBefunde();
    QTreeWidgetItem *baueGruppe(int von, int bis) const;
    void fuelleUmfang();
    void springe(const QTreeWidgetItem *zeile);

    const Veranstaltung &m_v;
    Lizenzquellen m_quellen;
    Veranstaltungspruefung m_ergebnis;
    QTimer m_takt;
    QLabel *m_stand = nullptr, *m_auslassung = nullptr;
    QCheckBox *m_mitHinweisen = nullptr;
    QTreeWidget *m_befunde = nullptr, *m_umfang = nullptr;
};

} // namespace tz

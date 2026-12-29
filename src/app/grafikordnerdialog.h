// Fertige Grafiken eines Ordners den Einblendungen zuordnen (Vorlageneditor).
#pragma once

#include "videosaetze.h"

#include <QDialog>

class QComboBox;
class QTableWidget;

namespace tz {

class Grafikordnerdialog : public QDialog {
    Q_OBJECT
public:
    explicit Grafikordnerdialog(const QString &ordner, QWidget *eltern = nullptr);
    bool leer() const { return m_dateien.isEmpty(); }
    // Vorlage nach dem Stand des Dialogs. `uebernommen`: Dateien, die im Ordner fehlen (vorlageWieSatz).
    bool baue(Videovorlage &v, QStringList *uebernommen, QString *fehler) const;

private:
    QList<Grafikdatei> m_dateien;
    QComboBox *m_aufbau = nullptr; // Aufbau eines mitgelieferten Satzes oder eigene Zuordnung
    QTableWidget *m_tabelle = nullptr;
};

} // namespace tz

// Kasten „Fehlersuche“ auf den Seiten des Dialogs „Zugangsdaten DTV/WDSF“:
// Antworten der Schnittstelle aufzeichnen und den Ordner dazu öffnen
// (abgleich/antwortaufzeichnung.h). Die Wahl speichert die Seite mit OK.
#pragma once

#include <QGroupBox>

class QCheckBox;

namespace tz {

class AufzeichnungsKasten : public QGroupBox {
    Q_OBJECT
public:
    // `schalter`: Beschriftung, `dazu`: was abgelegt wird und was nicht.
    AufzeichnungsKasten(const QString &schalter, const QString &dazu, const QString &ordner, bool an, QWidget *eltern = nullptr);
    QCheckBox *schalter() const { return m_schalter; }

signals:
    void fehler(const QString &text); // für die Meldungszeile der Seite

private:
    QCheckBox *m_schalter;
};

} // namespace tz
